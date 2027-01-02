#pragma once
#include "BaseView.hpp"
#include <lvgl.h>
#include <string>
#include <vector>

namespace cbdos {
namespace ui {

class WallpaperConfigView : public BaseView {
public:
    WallpaperConfigView();
    ~WallpaperConfigView() override = default;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;

private:
    struct BrowserEntry {
        std::string path;
        std::string name;
        bool isDir = false;
        bool isParent = false;
    };

    void refreshBrowserList();
    void navigateTo(const std::string& dir);

    static void default_btn_cb(lv_event_t* e);
    static void saved_flash_btn_cb(lv_event_t* e);
    static void animated_btn_cb(lv_event_t* e);
    static void quick_nav_btn_cb(lv_event_t* e);
    static void open_gallery_btn_cb(lv_event_t* e);
    static void browser_item_cb(lv_event_t* e);

    std::string m_currentDir = "/sdcard";
    std::vector<BrowserEntry> m_entries;
    lv_obj_t* m_pathLbl = nullptr;
    lv_obj_t* m_browserContainer = nullptr;
};

} // namespace ui
} // namespace cbdos
