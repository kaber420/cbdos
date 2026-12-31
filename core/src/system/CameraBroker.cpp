#include "cbdos/camera.hpp"
#include "cbdos/log.hpp"

#include <chrono>

namespace cbdos {
namespace camera {

static const char* TAG = "CameraBroker";

static uint64_t nowMs() {
    auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
}

const char* pixelFormatName(PixelFormat fmt) {
    switch (fmt) {
        case PixelFormat::RGB565: return "RGB565";
        case PixelFormat::YUV420: return "YUV420";
        case PixelFormat::JPEG:   return "JPEG";
        default:                  return "UNKNOWN";
    }
}

void setCameraProvider(ICameraProvider* provider) {
    CameraBroker::getInstance().setProvider(provider);
}

bool isHardwarePresent() {
    return CameraBroker::getInstance().isHardwarePresent();
}

// --- CameraSessionLease ---

CameraSessionLease::CameraSessionLease(uint32_t sessionId, CameraSensorInfo info)
    : m_sessionId(sessionId), m_valid(sessionId != 0), m_info(std::move(info)) {}

CameraSessionLease::~CameraSessionLease() {
    release();
}

CameraSessionLease::CameraSessionLease(CameraSessionLease&& other) noexcept
    : m_sessionId(other.m_sessionId), m_valid(other.m_valid), m_info(std::move(other.m_info)) {
    other.m_sessionId = 0;
    other.m_valid = false;
}

CameraSessionLease& CameraSessionLease::operator=(CameraSessionLease&& other) noexcept {
    if (this != &other) {
        release();
        m_sessionId = other.m_sessionId;
        m_valid = other.m_valid;
        m_info = std::move(other.m_info);
        other.m_sessionId = 0;
        other.m_valid = false;
    }
    return *this;
}

bool CameraSessionLease::isValid() const {
    return m_valid && CameraBroker::getInstance().isSessionValid(m_sessionId);
}

bool CameraSessionLease::captureFrame(CameraFrame& outFrame, uint32_t timeoutMs) {
    if (!m_valid) return false;
    return CameraBroker::getInstance().captureFrameForSession(m_sessionId, outFrame, timeoutMs);
}

void CameraSessionLease::releaseFrame(CameraFrame& frame) {
    if (!m_valid) return;
    CameraBroker::getInstance().releaseFrameForSession(m_sessionId, frame);
}

bool CameraSessionLease::encodeJpeg(const CameraFrame& frame, std::vector<uint8_t>& outJpeg, uint8_t quality) {
    if (!m_valid) return false;
    return CameraBroker::getInstance().encodeJpegForSession(m_sessionId, frame, outJpeg, quality);
}

CameraSensorInfo CameraSessionLease::sensorInfo() const {
    return m_info;
}

void CameraSessionLease::release() {
    if (m_valid && m_sessionId != 0) {
        uint32_t sid = m_sessionId;
        m_valid = false;
        m_sessionId = 0;
        CameraBroker::getInstance().releaseSession(sid);
    }
}

// --- CameraBroker ---

CameraBroker& CameraBroker::getInstance() {
    static CameraBroker instance;
    return instance;
}

const char* CameraBroker::accessModeScopeLabel(AccessMode mode) {
    switch (mode) {
        case AccessMode::QrScanOnly:    return "Solo lectura QR";
        case AccessMode::PreviewStream: return "Vista previa";
        case AccessMode::StillPhoto:    return "Captura de foto";
        default:                        return "Acceso a camara";
    }
}

void CameraBroker::setProvider(ICameraProvider* provider) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_provider = provider;
    m_sensorProbed = false;
    m_lastSensorInfo = CameraSensorInfo{};
}

ICameraProvider* CameraBroker::getProvider() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_provider;
}

bool CameraBroker::isHardwarePresent() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_provider != nullptr && m_provider->isHardwareDeclared();
}

std::vector<uint8_t> CameraBroker::scanI2cBus() {
    ICameraProvider* provider = nullptr;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        provider = m_provider;
    }
    if (!provider || !provider->isHardwareDeclared()) {
        return {};
    }
    return provider->scanI2cBus();
}

bool CameraBroker::probeSensor(CameraSensorInfo& outInfo) {
    ICameraProvider* provider = nullptr;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        provider = m_provider;
    }
    if (!provider || !provider->isHardwareDeclared()) {
        outInfo = CameraSensorInfo{};
        return false;
    }

    CameraSensorInfo probed;
    bool ok = provider->probeSensor(probed);
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_sensorProbed = true;
        m_lastSensorInfo = probed;
    }
    outInfo = probed;
    return ok;
}

CameraStatus CameraBroker::getStatus() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    CameraStatus st;
    st.hardwareDeclared = (m_provider != nullptr && m_provider->isHardwareDeclared());
    st.sensorDetected = m_sensorProbed && m_lastSensorInfo.detected;
    st.sensor = m_lastSensorInfo;
    st.sessionActive = m_sessionActive;
    st.activeAppId = m_activeAppId;
    st.activeAppName = m_activeAppName;
    st.activeMode = m_activeMode;
    st.framesCaptured = m_framesCaptured;
    return st;
}

void CameraBroker::requestSession(
    const CameraRequest& req,
    std::function<void(cbdos::permissions::GrantResult, std::unique_ptr<CameraSessionLease>)> onResult
) {
    if (!onResult) return;

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_provider || !m_provider->isHardwareDeclared()) {
            onResult(cbdos::permissions::GrantResult::Denied, nullptr);
            return;
        }
        if (m_sessionActive) {
            onResult(cbdos::permissions::GrantResult::Busy, nullptr);
            return;
        }
    }

    cbdos::permissions::PermissionRequest permReq;
    permReq.capability = cbdos::permissions::Capability::Camera;
    permReq.appId = req.appId;
    permReq.appName = req.appName;
    permReq.origin = req.origin;
    permReq.purpose = req.purpose;
    permReq.scopeLabel = accessModeScopeLabel(req.accessMode);

    cbdos::permissions::PermissionManager::getInstance().requestAccess(
        permReq,
        [this, req, onResult](cbdos::permissions::GrantResult result) {
            if (result != cbdos::permissions::GrantResult::Allowed) {
                onResult(result, nullptr);
                return;
            }

            ICameraProvider* provider = nullptr;
            uint32_t sessionId = 0;
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                if (!m_provider || !m_provider->isHardwareDeclared()) {
                    onResult(cbdos::permissions::GrantResult::Denied, nullptr);
                    return;
                }
                if (m_sessionActive) {
                    onResult(cbdos::permissions::GrantResult::Busy, nullptr);
                    return;
                }
                provider = m_provider;
                sessionId = m_nextSessionId++;
                if (m_nextSessionId == 0) m_nextSessionId = 1;
            }

            PixelFormat fmt = (req.accessMode == AccessMode::QrScanOnly)
                ? PixelFormat::YUV420
                : PixelFormat::RGB565;

            CameraSensorInfo info;
            if (!provider->openStream(fmt, info)) {
                CBD_LOG_E(TAG,
                    "No se pudo abrir el stream CSI para '%s'", req.appId.c_str());
                onResult(cbdos::permissions::GrantResult::Denied, nullptr);
                return;
            }

            uint32_t usageToken = cbdos::permissions::PermissionManager::getInstance().beginActiveUsage(
                cbdos::permissions::Capability::Camera,
                req.appName.empty() ? req.appId : req.appName,
                [this, sessionId]() {
                    this->revokeSession(sessionId);
                }
            );

            {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_sensorProbed = true;
                m_lastSensorInfo = info;
                m_sessionActive = true;
                m_activeSessionId = sessionId;
                m_activeUsageToken = usageToken;
                m_activeAppId = req.appId;
                m_activeAppName = req.appName;
                m_activeMode = req.accessMode;
                m_framesCaptured = 0;
                m_sessionStartMs = nowMs();
                m_sessionTimeoutMs = req.timeoutMs;
            }

            CBD_LOG_I(TAG,
                "Sesion de camara #%u concedida a '%s' (%s %ux%u)",
                sessionId, req.appId.c_str(), info.name.c_str(),
                info.nativeWidth, info.nativeHeight);

            std::unique_ptr<CameraSessionLease> lease(new CameraSessionLease(sessionId, info));
            onResult(cbdos::permissions::GrantResult::Allowed, std::move(lease));
        }
    );
}

void CameraBroker::revokeActiveSession() {
    uint32_t sid = 0;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_sessionActive) return;
        sid = m_activeSessionId;
    }
    revokeSession(sid);
}

void CameraBroker::revokeSession(uint32_t sessionId) {
    ICameraProvider* provider = nullptr;
    uint32_t usageToken = 0;
    std::string appId;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_sessionActive || m_activeSessionId != sessionId) return;
        provider = m_provider;
        usageToken = m_activeUsageToken;
        appId = m_activeAppId;

        m_sessionActive = false;
        m_activeSessionId = 0;
        m_activeUsageToken = 0;
        m_activeAppId.clear();
        m_activeAppName.clear();
        m_sessionStartMs = 0;
        m_sessionTimeoutMs = 0;
    }

    if (provider && provider->isStreamOpen()) {
        provider->closeStream();
    }
    if (usageToken != 0) {
        cbdos::permissions::PermissionManager::getInstance().endActiveUsage(usageToken);
    }

    CBD_LOG_I(TAG,
        "Sesion de camara #%u cerrada/revocada (app='%s')", sessionId, appId.c_str());
}

void CameraBroker::releaseSession(uint32_t sessionId) {
    revokeSession(sessionId);
}

void CameraBroker::tickWatchdog() {
    uint32_t expiredSid = 0;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_sessionActive || m_sessionTimeoutMs == 0) return;
        uint64_t elapsed = nowMs() - m_sessionStartMs;
        if (elapsed >= m_sessionTimeoutMs) {
            expiredSid = m_activeSessionId;
        }
    }
    if (expiredSid != 0) {
        CBD_LOG_W(TAG,
            "Watchdog de camara expirado en sesion #%u; revocando", expiredSid);
        revokeSession(expiredSid);
    }
}

bool CameraBroker::isSessionValid(uint32_t sessionId) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_sessionActive && m_activeSessionId == sessionId;
}

bool CameraBroker::captureFrameForSession(uint32_t sessionId, CameraFrame& outFrame, uint32_t timeoutMs) {
    ICameraProvider* provider = nullptr;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_sessionActive || m_activeSessionId != sessionId || !m_provider) {
            return false;
        }
        provider = m_provider;
    }

    bool ok = provider->captureFrame(outFrame, timeoutMs);
    if (ok) {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_sessionActive && m_activeSessionId == sessionId) {
            m_framesCaptured++;
        }
    }
    return ok;
}

void CameraBroker::releaseFrameForSession(uint32_t sessionId, CameraFrame& frame) {
    ICameraProvider* provider = nullptr;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_sessionActive || m_activeSessionId != sessionId || !m_provider) {
            return;
        }
        provider = m_provider;
    }
    provider->releaseFrame(frame);
}

bool CameraBroker::encodeJpegForSession(uint32_t sessionId, const CameraFrame& frame, std::vector<uint8_t>& outJpeg, uint8_t quality) {
    ICameraProvider* provider = nullptr;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_sessionActive || m_activeSessionId != sessionId || !m_provider) {
            return false;
        }
        provider = m_provider;
    }
    return provider->encodeJpeg(frame, outJpeg, quality);
}

} // namespace camera
} // namespace cbdos
