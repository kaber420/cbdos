#pragma once

#include "BaseView.hpp"
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>
#include <lvgl.h>

namespace cbdos {
namespace ui {

struct GalleryMediaItem {
    std::string id;
    std::string name;
    std::string folder;
    std::string path;      // Ruta virtual LVGL ("A:/...")
    std::string sdPath;    // Ruta real VFS/POSIX ("/sdcard/...")
    size_t sizeBytes = 0;
    bool isGif = false;
    const char* icon = nullptr;

    GalleryMediaItem() = default;
    GalleryMediaItem(const std::string& i,
                     const std::string& n,
                     const std::string& f,
                     const std::string& p,
                     const std::string& sp,
                     size_t sz,
                     bool gif,
                     const char* ic)
        : id(i), name(n), folder(f), path(p), sdPath(sp),
          sizeBytes(sz), isGif(gif), icon(ic) {}
};

struct GalleryAlbum {
    std::string name;
    std::string coverPath;
    bool coverIsGif = false;
    size_t itemCount = 0;
    size_t gifCount = 0;
};

class GalleryListView : public BaseView {
public:
    enum class MainTab : uint8_t {
        Photos = 0,
        Albums = 1
    };

    enum class SortMode : uint8_t {
        NameAsc = 0,
        SizeDesc = 1
    };

    GalleryListView();
    virtual ~GalleryListView() = default;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;
    void onShow() override;
    void onHide() override;
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) override;

    void refreshGallery();

    static std::string formatFileSize(size_t bytes);

private:
    struct ThumbJob {
        std::string lvglPath;
        lv_obj_t* imgObj = nullptr;
        lv_obj_t* placeholderObj = nullptr;
        int32_t targetW = 0;
        int32_t targetH = 0;
    };

    static bool isSystemOrHiddenName(const std::string& name);

    void loadDataFromSD();
    void sortMediaItems();
    void buildVisibleIndices();
    void buildAlbums();
    void updateHeaderBar();
    void renderTopBar();
    void renderContent();
    void renderPhotosGrid();
    void renderAlbumsGrid();
    void renderEmptyState(const char* message);

    void enterAlbum(const std::string& albumName);
    void exitAlbum();
    void openViewerAtVisibleIndex(int visibleIndex);

    // Motor progresivo de miniaturas en PSRAM / RAM
    void enqueueThumb(const std::string& lvglPath,
                      lv_obj_t* imgObj,
                      lv_obj_t* placeholderObj,
                      int32_t targetW,
                      int32_t targetH);
    void applyThumbToImage(lv_draw_buf_t* buf,
                           lv_obj_t* imgObj,
                           lv_obj_t* placeholderObj,
                           int32_t targetW,
                           int32_t targetH);
    lv_draw_buf_t* getCachedThumb(const std::string& lvglPath);
    void putCachedThumb(const std::string& lvglPath, lv_draw_buf_t* buf);
    lv_draw_buf_t* generateSquareThumbnail(const std::string& lvglPath, uint32_t thumbSize);
    void processNextThumbJob();
    void ensureThumbTimer();
    void stopThumbLoader();
    void clearThumbCache();

    static void tabPhotosBtnCb(lv_event_t* e);
    static void tabAlbumsBtnCb(lv_event_t* e);
    static void sortToggleBtnCb(lv_event_t* e);
    static void photoTileCb(lv_event_t* e);
    static void albumCardCb(lv_event_t* e);
    static void thumbTimerCb(lv_timer_t* t);

    // Contenedores UI
    lv_obj_t* m_topBar = nullptr;
    lv_obj_t* m_tabGroup = nullptr;
    lv_obj_t* m_tabPhotosBtn = nullptr;
    lv_obj_t* m_tabPhotosLbl = nullptr;
    lv_obj_t* m_tabAlbumsBtn = nullptr;
    lv_obj_t* m_tabAlbumsLbl = nullptr;
    lv_obj_t* m_albumInfoLbl = nullptr;
    lv_obj_t* m_rightControls = nullptr;
    lv_obj_t* m_countLbl = nullptr;
    lv_obj_t* m_sortBtn = nullptr;
    lv_obj_t* m_sortBtnLbl = nullptr;
    lv_obj_t* m_gridContainer = nullptr;

    // Estado de navegación
    MainTab m_mainTab = MainTab::Photos;
    SortMode m_sortMode = SortMode::NameAsc;
    std::string m_activeAlbum;
    bool m_needsRefresh = false;

    // Datos reales desde MicroSD
    std::vector<GalleryMediaItem> m_mediaItems;
    std::vector<int> m_visibleIndices;
    std::vector<GalleryAlbum> m_albums;

    // Caché LRU y cola progresiva de miniaturas
    uint32_t m_thumbSize = 128;
    size_t m_maxCachedThumbs = 48;
    std::unordered_map<std::string, lv_draw_buf_t*> m_thumbCache;
    std::deque<std::string> m_thumbLru;
    std::deque<ThumbJob> m_thumbQueue;
    lv_timer_t* m_thumbTimer = nullptr;
};

} // namespace ui
} // namespace cbdos
