#include "CameraView.hpp"
#include "lang.hpp"

#include "../gallery/GalleryListView.hpp"
#include "../gallery/GalleryView.hpp"
#include "UIManager.hpp"
#include "cbdos/notifications.hpp"
#include "cbdos/storage.hpp"
#include "themes/DefaultTheme.h"

#include <cstdio>
#include <cstring>
#include <ctime>

namespace cbdos {
namespace ui {

namespace {

using cbdos::apps::camera::lang::Key;
using cbdos::apps::camera::lang::tr;

static std::string makePhotoFilename() {
    uint32_t ms = lv_tick_get();
    std::time_t now = std::time(nullptr);
    char name[64];
    if (now > 1600000000) {
        struct tm tmBuf;
        localtime_r(&now, &tmBuf);
        std::snprintf(name, sizeof(name),
                      "IMG_%04d%02d%02d_%02d%02d%02d.jpg",
                      tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                      tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec);
    } else {
        std::snprintf(name, sizeof(name), "IMG_%010u.jpg", static_cast<unsigned>(ms));
    }
    return std::string(name);
}

} // namespace

CameraView::CameraView()
    : BaseView(tr(Key::APP_CAMERA)) {
}

CameraView::~CameraView() {
    stopCaptureThreadAndRelease();
}

bool CameraView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(m_container, lv_color_hex(0x05070B), 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 0, 0);
    lv_obj_set_style_pad_gap(m_container, 0, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    DefaultTheme::disableScroll(m_container);

    // Visor central
    m_viewport = lv_obj_create(m_container);
    lv_obj_set_width(m_viewport, LV_PCT(100));
    lv_obj_set_flex_grow(m_viewport, 1);
    lv_obj_set_style_bg_color(m_viewport, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(m_viewport, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m_viewport, 0, 0);
    lv_obj_set_style_radius(m_viewport, 0, 0);
    lv_obj_set_style_pad_all(m_viewport, 0, 0);
    DefaultTheme::disableScroll(m_viewport);

    m_previewImg = lv_image_create(m_viewport);
    lv_obj_center(m_previewImg);
    lv_obj_add_flag(m_previewImg, LV_OBJ_FLAG_HIDDEN);

    m_overlayLabel = lv_label_create(m_viewport);
    lv_label_set_text(m_overlayLabel, tr(Key::REQUESTING));
    lv_obj_set_style_text_color(m_overlayLabel, lv_color_hex(0xCBD5E1), 0);
    lv_obj_set_style_text_font(m_overlayLabel, &lv_font_montserrat_16, 0);
    lv_obj_center(m_overlayLabel);

    // Barra inferior de controles
    m_bottomBar = lv_obj_create(m_container);
    lv_obj_set_width(m_bottomBar, LV_PCT(100));
    lv_obj_set_height(m_bottomBar, 76);
    lv_obj_set_style_bg_color(m_bottomBar, lv_color_hex(0x0B1120), 0);
    lv_obj_set_style_bg_opa(m_bottomBar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m_bottomBar, 0, 0);
    lv_obj_set_style_border_side(m_bottomBar, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_width(m_bottomBar, 1, 0);
    lv_obj_set_style_border_color(m_bottomBar, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_radius(m_bottomBar, 0, 0);
    lv_obj_set_style_pad_hor(m_bottomBar, 18, 0);
    lv_obj_set_style_pad_ver(m_bottomBar, 8, 0);
    DefaultTheme::disableScroll(m_bottomBar);

    // Info izquierda: sensor + resolución + FPS
    m_infoLabel = lv_label_create(m_bottomBar);
    lv_label_set_text(m_infoLabel, "MIPI-CSI • --");
    lv_obj_set_style_text_color(m_infoLabel, lv_color_hex(0x94A3B8), 0);
    lv_obj_set_style_text_font(m_infoLabel, &lv_font_montserrat_14, 0);
    lv_obj_align(m_infoLabel, LV_ALIGN_LEFT_MID, 0, 0);

    // Botón obturador central
    m_shutterBtn = lv_button_create(m_bottomBar);
    lv_obj_set_size(m_shutterBtn, 58, 58);
    lv_obj_set_style_radius(m_shutterBtn, 29, 0);
    lv_obj_set_style_bg_color(m_shutterBtn, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(m_shutterBtn, 3, 0);
    lv_obj_set_style_border_color(m_shutterBtn, lv_color_hex(0x06B6D4), 0);
    lv_obj_align(m_shutterBtn, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_event_cb(m_shutterBtn, shutterBtnCb, LV_EVENT_CLICKED, this);

    lv_obj_t* shutterIcon = lv_label_create(m_shutterBtn);
    lv_label_set_text(shutterIcon, LV_SYMBOL_IMAGE);
    lv_obj_set_style_text_color(shutterIcon, lv_color_hex(0x0F172A), 0);
    lv_obj_center(shutterIcon);

    // Controles derecha: Galería + Reanudar (oculto mientras hay stream)
    lv_obj_t* rightBox = lv_obj_create(m_bottomBar);
    lv_obj_set_size(rightBox, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(rightBox, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(rightBox, 0, 0);
    lv_obj_set_style_pad_all(rightBox, 0, 0);
    lv_obj_set_style_pad_gap(rightBox, 8, 0);
    lv_obj_set_flex_flow(rightBox, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(rightBox, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_align(rightBox, LV_ALIGN_RIGHT_MID, 0, 0);

    m_retryBtn = lv_button_create(rightBox);
    lv_obj_set_style_bg_color(m_retryBtn, lv_color_hex(0x06B6D4), 0);
    lv_obj_set_style_radius(m_retryBtn, 10, 0);
    lv_obj_set_style_pad_hor(m_retryBtn, 12, 0);
    lv_obj_set_style_pad_ver(m_retryBtn, 8, 0);
    lv_obj_add_event_cb(m_retryBtn, retryBtnCb, LV_EVENT_CLICKED, this);
    lv_obj_t* retryLbl = lv_label_create(m_retryBtn);
    lv_label_set_text(retryLbl, tr(Key::RETRY));
    lv_obj_set_style_text_color(retryLbl, lv_color_hex(0x0F172A), 0);
    lv_obj_add_flag(m_retryBtn, LV_OBJ_FLAG_HIDDEN);

    m_galleryBtn = lv_button_create(rightBox);
    lv_obj_set_style_bg_color(m_galleryBtn, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_radius(m_galleryBtn, 10, 0);
    lv_obj_set_style_pad_hor(m_galleryBtn, 12, 0);
    lv_obj_set_style_pad_ver(m_galleryBtn, 8, 0);
    lv_obj_add_event_cb(m_galleryBtn, galleryBtnCb, LV_EVENT_CLICKED, this);
    lv_obj_t* galLbl = lv_label_create(m_galleryBtn);
    lv_label_set_text(galLbl, tr(Key::GALLERY));
    lv_obj_set_style_text_color(galLbl, lv_color_hex(0xF8FAFC), 0);

    m_lastFpsTickMs = lv_tick_get();
    m_uiTimer = lv_timer_create(uiTimerCb, 33, this);

    requestCameraSession();
    return true;
}

void CameraView::onDestroy() {
    *m_alive = false;
    if (m_uiTimer) {
        lv_timer_delete(m_uiTimer);
        m_uiTimer = nullptr;
    }
    stopCaptureThreadAndRelease();
}

void CameraView::onThemeChanged(cbdos::theme::ThemeType /*theme*/, const cbdos::theme::ThemePalette& /*palette*/) {
    // La vista de cámara mantiene fondo oscuro neutro para no alterar la percepción de color del visor.
}

void CameraView::requestCameraSession() {
    auto& broker = cbdos::camera::CameraBroker::getInstance();
    if (!broker.isHardwarePresent()) {
        updateStatusOverlay(tr(Key::NO_CAMERA), true);
        setResumeButtonVisible(false);
        return;
    }

    stopCaptureThreadAndRelease();
    m_sessionRevoked = false;
    updateStatusOverlay(tr(Key::REQUESTING), true);
    setResumeButtonVisible(false);

    cbdos::camera::CameraRequest req;
    req.appId = "camera";
    req.appName = tr(Key::APP_CAMERA);
    req.origin = cbdos::permissions::CallerOrigin::SystemNative;
    req.purpose = "Vista previa y captura de foto";
    req.accessMode = cbdos::camera::AccessMode::PreviewStream;
    req.timeoutMs = 0;

    auto alive = m_alive;
    broker.requestSession(
        req,
        [this, alive](cbdos::permissions::GrantResult result,
                      std::unique_ptr<cbdos::camera::CameraSessionLease> lease) {
            if (!(*alive)) {
                return;
            }
            if (result == cbdos::permissions::GrantResult::BlockedByPolicy) {
                updateStatusOverlay(tr(Key::BLOCKED_POLICY), true);
                setResumeButtonVisible(true);
                return;
            }
            if (result == cbdos::permissions::GrantResult::Busy) {
                updateStatusOverlay(tr(Key::BUSY), true);
                setResumeButtonVisible(true);
                return;
            }
            if (result != cbdos::permissions::GrantResult::Allowed || !lease || !lease->isValid()) {
                updateStatusOverlay(tr(Key::DENIED_OR_ERROR), true);
                setResumeButtonVisible(true);
                return;
            }

            m_lease = std::move(lease);
            m_sensorInfo = m_lease->sensorInfo();
            updateStatusOverlay("", false);
            setResumeButtonVisible(false);
            updateInfoLabel();
            startCaptureThread();
        }
    );
}

void CameraView::startCaptureThread() {
    if (m_running.exchange(true)) {
        return;
    }
    m_captureThread = std::thread([this]() {
        captureLoop();
    });
}

void CameraView::stopCaptureThreadAndRelease() {
    m_running = false;
    if (m_captureThread.joinable()) {
        m_captureThread.join();
    }
    m_lease.reset();

    for (int i = 0; i < 2; ++i) {
        if (!m_previewBuf[i].empty()) {
            std::memset(m_previewBuf[i].data(), 0, m_previewBuf[i].size() * sizeof(uint16_t));
            m_previewBuf[i].clear();
        }
    }
    m_previewW = 0;
    m_previewH = 0;
    m_frameDirty = false;
}

void CameraView::captureLoop() {
    while (m_running.load()) {
        if (!m_lease || !m_lease->isValid()) {
            m_sessionRevoked = true;
            break;
        }

        cbdos::camera::CameraFrame frame;
        if (!m_lease->captureFrame(frame, 200)) {
            continue;
        }

        if (!frame.data || frame.size == 0 || frame.width < 2 || frame.height < 2) {
            m_lease->releaseFrame(frame);
            continue;
        }

        if (m_capturePhotoRequested.exchange(false)) {
            std::string savedPath;
            bool ok = saveFrameAsJpeg(frame, savedPath);

            cbdos::notifications::NotificationItem item;
            item.id = "camera_photo";
            item.title = tr(Key::APP_CAMERA);
            item.sourceApp = "camera";
            item.timestampMs = lv_tick_get();

            if (ok) {
                size_t slash = savedPath.rfind('/');
                std::string savedName = (slash != std::string::npos) ? savedPath.substr(slash + 1) : savedPath;
                {
                    std::lock_guard<std::mutex> lock(m_photoMutex);
                    m_lastPhotoPath = savedPath;
                    m_lastPhotoName = savedName;
                }
                item.body = std::string(tr(Key::PHOTO_SAVED)) + ": " + savedName;
                item.onClick = [savedPath, savedName]() {
                    UIManager::getInstance().pushView(std::make_shared<GalleryView>(savedPath, savedName));
                };
            } else if (!cbdos::storage::isSdMounted()) {
                item.body = tr(Key::SD_NOT_MOUNTED);
                item.priority = cbdos::notifications::Priority::High;
            } else {
                item.body = tr(Key::SAVE_ERROR);
                item.priority = cbdos::notifications::Priority::High;
            }

            cbdos::notifications::PushOptions opts;
            opts.showToast = true;
            opts.toastDurationMs = 2500;
            cbdos::notifications::NotificationCenter::getInstance().push(item, opts);
        }

        if (frame.format == cbdos::camera::PixelFormat::RGB565) {
            uint16_t dstW = static_cast<uint16_t>(frame.width / 2);
            uint16_t dstH = static_cast<uint16_t>(frame.height / 2);
            size_t totalPx = static_cast<size_t>(dstW) * dstH;

            int backIdx = 1 - m_frontBufIdx.load(std::memory_order_acquire);
            if (m_previewBuf[backIdx].size() != totalPx) {
                m_previewBuf[backIdx].resize(totalPx);
            }

            const uint16_t* src = reinterpret_cast<const uint16_t*>(frame.data);
            uint16_t* dst = m_previewBuf[backIdx].data();
            const uint32_t srcW = frame.width;

            for (uint32_t y = 0; y < dstH; ++y) {
                const uint16_t* srcRow = src + (y * 2) * srcW;
                uint16_t* dstRow = dst + y * dstW;
                for (uint32_t x = 0; x < dstW; ++x) {
                    dstRow[x] = srcRow[x * 2];
                }
            }

            m_previewW = dstW;
            m_previewH = dstH;
            m_frontBufIdx.store(backIdx, std::memory_order_release);
            m_frameDirty.store(true, std::memory_order_release);
            m_framesThisSec.fetch_add(1, std::memory_order_relaxed);
        }

        m_lease->releaseFrame(frame);
    }
}

bool CameraView::saveFrameAsJpeg(const cbdos::camera::CameraFrame& frame, std::string& outPath) {
    if (!cbdos::storage::isSdMounted() || !m_lease) {
        return false;
    }

    std::vector<uint8_t> jpegData;
    if (!m_lease->encodeJpeg(frame, jpegData, 85) || jpegData.empty()) {
        return false;
    }

    cbdos::storage::makeDir("/sdcard/DCIM");
    std::string filename = makePhotoFilename();
    outPath = "/sdcard/DCIM/" + filename;

    FILE* f = std::fopen(outPath.c_str(), "wb");
    if (!f) {
        return false;
    }

    bool ok = (std::fwrite(jpegData.data(), 1, jpegData.size(), f) == jpegData.size());
    std::fclose(f);
    if (!ok) {
        std::remove(outPath.c_str());
    }
    return ok;
}

void CameraView::updateStatusOverlay(const char* text, bool showOverlay) {
    if (m_overlayLabel) {
        lv_label_set_text(m_overlayLabel, text ? text : "");
        if (showOverlay) {
            lv_obj_remove_flag(m_overlayLabel, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_overlayLabel, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (m_previewImg && showOverlay) {
        lv_obj_add_flag(m_previewImg, LV_OBJ_FLAG_HIDDEN);
    }
}

void CameraView::setResumeButtonVisible(bool visible) {
    if (!m_retryBtn) return;
    if (visible) {
        lv_obj_remove_flag(m_retryBtn, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(m_retryBtn, LV_OBJ_FLAG_HIDDEN);
    }
}

void CameraView::updateInfoLabel() {
    if (!m_infoLabel) return;
    char buf[96];
    const char* name = m_sensorInfo.name.empty() ? "MIPI-CSI" : m_sensorInfo.name.c_str();
    std::snprintf(buf, sizeof(buf), "%s • %ux%u • %u fps",
                  name,
                  static_cast<unsigned>(m_sensorInfo.nativeWidth),
                  static_cast<unsigned>(m_sensorInfo.nativeHeight),
                  static_cast<unsigned>(m_currentFps));
    lv_label_set_text(m_infoLabel, buf);
}

void CameraView::openGallery() {
    std::string path;
    std::string name;
    {
        std::lock_guard<std::mutex> lock(m_photoMutex);
        path = m_lastPhotoPath;
        name = m_lastPhotoName;
    }
    if (!path.empty()) {
        UIManager::getInstance().pushView(std::make_shared<GalleryView>(path, name));
    } else {
        UIManager::getInstance().pushView(std::make_shared<GalleryListView>());
    }
}

void CameraView::uiTimerCb(lv_timer_t* timer) {
    auto* self = static_cast<CameraView*>(lv_timer_get_user_data(timer));
    if (!self) return;

    uint32_t nowMs = lv_tick_get();

    if (self->m_sessionRevoked.exchange(false)) {
        self->stopCaptureThreadAndRelease();
        self->updateStatusOverlay(tr(Key::SESSION_STOPPED), true);
        self->setResumeButtonVisible(true);
        return;
    }

    if (self->m_frameDirty.exchange(false, std::memory_order_acquire)) {
        int frontIdx = self->m_frontBufIdx.load(std::memory_order_acquire);
        auto& buf = self->m_previewBuf[frontIdx];
        if (!buf.empty() && self->m_previewW > 0 && self->m_previewH > 0 && self->m_previewImg) {
            self->m_imgDsc.header.magic = LV_IMAGE_HEADER_MAGIC;
            self->m_imgDsc.header.cf = LV_COLOR_FORMAT_RGB565;
            self->m_imgDsc.header.flags = 0;
            self->m_imgDsc.header.w = self->m_previewW;
            self->m_imgDsc.header.h = self->m_previewH;
            self->m_imgDsc.header.stride = static_cast<uint32_t>(self->m_previewW) * 2;
            self->m_imgDsc.data_size = static_cast<uint32_t>(buf.size() * sizeof(uint16_t));
            self->m_imgDsc.data = reinterpret_cast<const uint8_t*>(buf.data());

            lv_image_set_src(self->m_previewImg, &self->m_imgDsc);
            lv_obj_remove_flag(self->m_previewImg, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(self->m_previewImg);
        }
    }

    if (nowMs - self->m_lastFpsTickMs >= 1000) {
        self->m_currentFps = self->m_framesThisSec.exchange(0, std::memory_order_relaxed);
        self->m_lastFpsTickMs = nowMs;
        if (self->m_running.load()) {
            self->updateInfoLabel();
        }
    }
}

void CameraView::shutterBtnCb(lv_event_t* e) {
    auto* self = static_cast<CameraView*>(lv_event_get_user_data(e));
    if (!self || !self->m_running.load()) return;
    self->m_capturePhotoRequested.store(true);
}

void CameraView::galleryBtnCb(lv_event_t* e) {
    auto* self = static_cast<CameraView*>(lv_event_get_user_data(e));
    if (!self) return;
    self->openGallery();
}

void CameraView::retryBtnCb(lv_event_t* e) {
    auto* self = static_cast<CameraView*>(lv_event_get_user_data(e));
    if (!self) return;
    self->requestCameraSession();
}

} // namespace ui
} // namespace cbdos
