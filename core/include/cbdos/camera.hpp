#pragma once

#include "cbdos/permissions.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace cbdos {
namespace camera {

enum class AccessMode : uint8_t {
    QrScanOnly = 0,
    PreviewStream = 1,
    StillPhoto = 2
};

enum class PixelFormat : uint8_t {
    Unknown = 0,
    RGB565 = 1,
    YUV420 = 2,
    JPEG = 3
};

struct CameraSensorInfo {
    bool detected = false;
    std::string name;
    uint8_t sccbAddr = 0;
    uint16_t chipId = 0;
    uint16_t nativeWidth = 0;
    uint16_t nativeHeight = 0;
    uint8_t fps = 0;
};

struct CameraFrame {
    uint8_t* data = nullptr;
    size_t size = 0;
    uint16_t width = 0;
    uint16_t height = 0;
    PixelFormat format = PixelFormat::Unknown;
    uint64_t timestampUs = 0;
    int32_t driverIndex = -1;
};

struct CameraRequest {
    std::string appId;
    std::string appName;
    cbdos::permissions::CallerOrigin origin = cbdos::permissions::CallerOrigin::SystemNative;
    std::string purpose;
    AccessMode accessMode = AccessMode::PreviewStream;
    uint32_t timeoutMs = 30000;
};

struct CameraStatus {
    bool hardwareDeclared = false;
    bool sensorDetected = false;
    bool sessionActive = false;
    std::string activeAppId;
    std::string activeAppName;
    AccessMode activeMode = AccessMode::PreviewStream;
    uint32_t framesCaptured = 0;
    CameraSensorInfo sensor;
};

class ICameraProvider {
public:
    virtual ~ICameraProvider() = default;

    virtual bool isHardwareDeclared() const = 0;
    virtual std::vector<uint8_t> scanI2cBus() = 0;
    virtual bool probeSensor(CameraSensorInfo& outInfo) = 0;
    virtual bool openStream(PixelFormat preferredFormat, CameraSensorInfo& outInfo) = 0;
    virtual void closeStream() = 0;
    virtual bool captureFrame(CameraFrame& outFrame, uint32_t timeoutMs) = 0;
    virtual void releaseFrame(CameraFrame& frame) = 0;
    virtual bool encodeJpeg(const CameraFrame& /*frame*/, std::vector<uint8_t>& /*outJpeg*/, uint8_t /*quality*/ = 85) {
        return false;
    }
    virtual bool isStreamOpen() const = 0;
};

class CameraBroker;

class CameraSessionLease {
public:
    CameraSessionLease() = default;
    ~CameraSessionLease();

    CameraSessionLease(const CameraSessionLease&) = delete;
    CameraSessionLease& operator=(const CameraSessionLease&) = delete;

    CameraSessionLease(CameraSessionLease&& other) noexcept;
    CameraSessionLease& operator=(CameraSessionLease&& other) noexcept;

    bool isValid() const;
    bool captureFrame(CameraFrame& outFrame, uint32_t timeoutMs = 1000);
    void releaseFrame(CameraFrame& frame);
    bool encodeJpeg(const CameraFrame& frame, std::vector<uint8_t>& outJpeg, uint8_t quality = 85);
    CameraSensorInfo sensorInfo() const;
    void release();

private:
    friend class CameraBroker;
    CameraSessionLease(uint32_t sessionId, CameraSensorInfo info);

    uint32_t m_sessionId = 0;
    bool m_valid = false;
    CameraSensorInfo m_info;
};

class CameraBroker {
public:
    static CameraBroker& getInstance();

    void setProvider(ICameraProvider* provider);
    ICameraProvider* getProvider() const;
    bool isHardwarePresent() const;

    std::vector<uint8_t> scanI2cBus();
    bool probeSensor(CameraSensorInfo& outInfo);
    CameraStatus getStatus() const;

    void requestSession(
        const CameraRequest& req,
        std::function<void(cbdos::permissions::GrantResult, std::unique_ptr<CameraSessionLease>)> onResult
    );

    void revokeActiveSession();
    void tickWatchdog();

private:
    friend class CameraSessionLease;

    CameraBroker() = default;
    ~CameraBroker() = default;
    CameraBroker(const CameraBroker&) = delete;
    CameraBroker& operator=(const CameraBroker&) = delete;

    void releaseSession(uint32_t sessionId);
    void revokeSession(uint32_t sessionId);
    bool captureFrameForSession(uint32_t sessionId, CameraFrame& outFrame, uint32_t timeoutMs);
    void releaseFrameForSession(uint32_t sessionId, CameraFrame& frame);
    bool encodeJpegForSession(uint32_t sessionId, const CameraFrame& frame, std::vector<uint8_t>& outJpeg, uint8_t quality);
    bool isSessionValid(uint32_t sessionId) const;

    static const char* accessModeScopeLabel(AccessMode mode);

    mutable std::mutex m_mutex;
    ICameraProvider* m_provider = nullptr;

    bool m_sensorProbed = false;
    CameraSensorInfo m_lastSensorInfo;

    bool m_sessionActive = false;
    uint32_t m_nextSessionId = 1;
    uint32_t m_activeSessionId = 0;
    uint32_t m_activeUsageToken = 0;
    std::string m_activeAppId;
    std::string m_activeAppName;
    AccessMode m_activeMode = AccessMode::PreviewStream;
    uint32_t m_framesCaptured = 0;
    uint64_t m_sessionStartMs = 0;
    uint32_t m_sessionTimeoutMs = 0;
};

void setCameraProvider(ICameraProvider* provider);
bool isHardwarePresent();

const char* pixelFormatName(PixelFormat fmt);

} // namespace camera
} // namespace cbdos
