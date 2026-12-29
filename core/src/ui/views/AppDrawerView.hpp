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
    void setupLayout();
    void createCards();
    void showAppContextMenu(const std::string& appId, const std::string& appTitle);
    void hideContextMenu();

    static void cardEventCb(lv_event_t* e);
    static void backdropEventCb(lv_event_t* e);
    static void toggleDashboardBtnCb(lv_event_t* e);
    static void toggleRailBtnCb(lv_event_t* e);
    static void closeMenuBtnCb(lv_event_t* e);

    std::vector<lv_obj_t*> m_cardObjs;
    lv_obj_t* m_ctxMask;
    std::string m_selectedAppId;
    std::string m_selectedAppTitle;
    bool m_longPressConsumed;
};

} // namespace ui
} // namespace cbdos
