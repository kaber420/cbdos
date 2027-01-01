#pragma once

#include "BaseView.hpp"
#include "GalleryListView.hpp"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include <lvgl.h>

namespace cbdos {
namespace ui {

class GalleryView : public BaseView {
public:
    GalleryView(const std::string& imagePath, const std::string& imageName);
    GalleryView(std::vector<GalleryMediaItem> items,
                int startIndex,
                std::function<void()> onListChanged = nullptr);
    virtual ~GalleryView() = default;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) override;

    const std::string& getImagePath() const;
    const std::string& getImageName() const;

private:
    enum class ZoomMode : uint8_t {
        Fit = 0,
        Zoom100 = 1,
        Zoom150 = 2,
        Zoom200 = 3
    };

    void normalizeItemPaths(GalleryMediaItem& item);
    void buildToolbar();
    void renderCurrentItem();
    void applyTransform();
    void destroyFittedBuf();
    bool tryPrepareFittedBuffer(const std::string& path, uint32_t targetW, uint32_t targetH);
    void updateHeaderAndToolbarState();
    void destroyGifWidget();
    void setHudVisible(bool visible);
    void navigateDelta(int delta);
    void stopSlideshow();
    void toggleSlideshow();

    void closeModal();
    void showInfoModal();
    void showDeleteConfirmModal();
    void performDeleteCurrentItem();
    void applyAsWallpaper();

    static void viewportClickCb(lv_event_t* e);
    static void viewportGestureCb(lv_event_t* e);
    static void prevBtnCb(lv_event_t* e);
    static void nextBtnCb(lv_event_t* e);
    static void zoomBtnCb(lv_event_t* e);
    static void rotateBtnCb(lv_event_t* e);
    static void slideshowBtnCb(lv_event_t* e);
    static void infoBtnCb(lv_event_t* e);
    static void wallpaperBtnCb(lv_event_t* e);
    static void deleteBtnCb(lv_event_t* e);
    static void modalCloseCb(lv_event_t* e);
    static void modalConfirmDeleteCb(lv_event_t* e);
    static void slideshowTimerCb(lv_timer_t* t);

    std::vector<GalleryMediaItem> m_items;
    int m_currentIndex = 0;
    std::function<void()> m_onListChanged;

    // Fallback strings para getImagePath()/getImageName()
    std::string m_emptyStr;

    // Estado de visualización
    ZoomMode m_zoomMode = ZoomMode::Fit;
    int32_t m_rotationDeg = 0;
    uint32_t m_imgWidth = 0;
    uint32_t m_imgHeight = 0;
    bool m_hudVisible = true;
    bool m_slideshowActive = false;

    // Widgets principales
    lv_obj_t* m_viewport = nullptr;
    lv_obj_t* m_imgObj = nullptr;
    lv_obj_t* m_gifObj = nullptr;
    lv_obj_t* m_errorLbl = nullptr;
    lv_draw_buf_t* m_fittedBuf = nullptr;
    std::string m_fittedPath;
    uint32_t m_fittedW = 0;
    uint32_t m_fittedH = 0;

    // Barra flotante de acciones
    lv_obj_t* m_toolbar = nullptr;
    lv_obj_t* m_prevBtn = nullptr;
    lv_obj_t* m_nextBtn = nullptr;
    lv_obj_t* m_zoomBtn = nullptr;
    lv_obj_t* m_zoomLbl = nullptr;
    lv_obj_t* m_rotateBtn = nullptr;
    lv_obj_t* m_slideshowBtn = nullptr;
    lv_obj_t* m_slideshowLbl = nullptr;
    lv_obj_t* m_infoBtn = nullptr;
    lv_obj_t* m_wallpaperBtn = nullptr;
    lv_obj_t* m_deleteBtn = nullptr;

    // Modales superpuestos
    lv_obj_t* m_modalBackdrop = nullptr;
    lv_timer_t* m_slideshowTimer = nullptr;
};

} // namespace ui
} // namespace cbdos
