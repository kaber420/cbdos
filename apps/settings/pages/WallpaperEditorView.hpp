#pragma once

#include "BaseView.hpp"
#include "WallpaperManager.h"
#include <lvgl.h>
#include <functional>
#include <string>

namespace cbdos {
namespace ui {

class WallpaperEditorView : public BaseView {
public:
    explicit WallpaperEditorView(const std::string& imagePath,
                                 std::function<void(bool)> onApplied = nullptr);
    ~WallpaperEditorView() override;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;

private:
    void cleanupResources();
    void buildErrorState(const char* message);
    void buildEditorUi();
    void refreshPreview();
    void updateModeButtons();
    void updateInfoLabel();
    void setMode(WallpaperFitMode mode);
    void adjustZoom(float delta);
    void resetCrop();
    void applyWallpaper();

    static void modeBtnCb(lv_event_t* e);
    static void zoomOutBtnCb(lv_event_t* e);
    static void zoomInBtnCb(lv_event_t* e);
    static void centerBtnCb(lv_event_t* e);
    static void cancelBtnCb(lv_event_t* e);
    static void applyBtnCb(lv_event_t* e);
    static void previewTouchCb(lv_event_t* e);

    std::string m_imagePath;
    std::function<void(bool)> m_onApplied;

    WallpaperDecodedImage m_srcImg{};
    WallpaperFitOptions m_opts{};
    uint32_t m_targetW = 0;
    uint32_t m_targetH = 0;

    lv_draw_buf_t* m_previewBuf = nullptr;
    uint32_t m_previewW = 0;
    uint32_t m_previewH = 0;

    lv_obj_t* m_previewFrame = nullptr;
    lv_obj_t* m_previewImg = nullptr;
    lv_obj_t* m_infoLbl = nullptr;

    lv_obj_t* m_btnCover = nullptr;
    lv_obj_t* m_btnContain = nullptr;
    lv_obj_t* m_btnStretch = nullptr;
    lv_obj_t* m_btnZoomOut = nullptr;
    lv_obj_t* m_btnZoomIn = nullptr;
    lv_obj_t* m_btnCenter = nullptr;

    bool m_dragging = false;
    lv_point_t m_lastPoint{};
};

} // namespace ui
} // namespace cbdos
