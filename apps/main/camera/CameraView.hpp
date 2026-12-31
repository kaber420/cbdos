#pragma once

#include "BaseView.hpp"
#include "cbdos/camera.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace cbdos {
namespace ui {

class CameraView : public BaseView {
public:
    CameraView();
    ~CameraView() override;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) override;

private:
    void requestCameraSession();
    void startCaptureThread();
    void stopCaptureThreadAndRelease();
    void captureLoop();
    bool saveFrameAsJpeg(const cbdos::camera::CameraFrame& frame, std::string& outPath);

    void updateStatusOverlay(const char* text, bool showOverlay);
    void setResumeButtonVisible(bool visible);
    void updateInfoLabel();
    void openGallery();

    static void uiTimerCb(lv_timer_t* timer);
    static void shutterBtnCb(lv_event_t* e);
    static void galleryBtnCb(lv_event_t* e);
    static void retryBtnCb(lv_event_t* e);

    // UI
    lv_obj_t* m_viewport = nullptr;
    lv_obj_t* m_previewImg = nullptr;
    lv_obj_t* m_overlayLabel = nullptr;
    lv_obj_t* m_bottomBar = nullptr;
    lv_obj_t* m_infoLabel = nullptr;
    lv_obj_t* m_shutterBtn = nullptr;
    lv_obj_t* m_galleryBtn = nullptr;
    lv_obj_t* m_retryBtn = nullptr;

    lv_timer_t* m_uiTimer = nullptr;
    lv_image_dsc_t m_imgDsc = {};

    // Sesión y concurrencia
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
    std::unique_ptr<cbdos::camera::CameraSessionLease> m_lease;
    cbdos::camera::CameraSensorInfo m_sensorInfo;
    std::thread m_captureThread;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_capturePhotoRequested{false};
    std::atomic<bool> m_frameDirty{false};
    std::atomic<bool> m_sessionRevoked{false};

    // Doble buffer RGB565 para vista previa (downscale 2:1)
    std::vector<uint16_t> m_previewBuf[2];
    std::atomic<int> m_frontBufIdx{0};
    uint16_t m_previewW = 0;
    uint16_t m_previewH = 0;

    // Telemetría FPS y última foto
    std::atomic<uint32_t> m_framesThisSec{0};
    uint32_t m_lastFpsTickMs = 0;
    uint32_t m_currentFps = 0;

    std::mutex m_photoMutex;
    std::string m_lastPhotoPath;
    std::string m_lastPhotoName;
};

} // namespace ui
} // namespace cbdos
