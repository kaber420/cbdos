#pragma once
#include "BaseView.hpp"
#include "../AppRegistry.hpp"
#include <string>
#include <vector>

namespace cbdos {
namespace ui {

class AppDrawerView : public BaseView {
public:
    AppDrawerView();
    ~AppDrawerView() override = default;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) override;

private:
    void buildPages();
    void updatePageDots(size_t activePage);
    void showAppContextMenu(const std::string& appId, const std::string& appTitle);
    void hideContextMenu();

    static void pagerScrollEventCb(lv_event_t* e);
    static void dotClickEventCb(lv_event_t* e);
    static void cardEventCb(lv_event_t* e);
    static void backdropEventCb(lv_event_t* e);
    static void toggleDashboardBtnCb(lv_event_t* e);
    static void toggleRailBtnCb(lv_event_t* e);
    static void closeMenuBtnCb(lv_event_t* e);

    lv_obj_t* m_pager;
    lv_obj_t* m_dotsBar;
    std::vector<lv_obj_t*> m_pages;
    std::vector<lv_obj_t*> m_dots;
    std::vector<lv_obj_t*> m_cardObjs;
    lv_obj_t* m_ctxMask;
    std::string m_selectedAppId;
    std::string m_selectedAppTitle;
    size_t m_currentPage;
    bool m_longPressConsumed;
};

} // namespace ui
} // namespace cbdos
