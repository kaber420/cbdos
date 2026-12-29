#pragma once
#include "BaseView.hpp"
#include "../AppRegistry.hpp"
#include <string>
#include <vector>

namespace cbdos {
namespace ui {

class DashboardView : public BaseView {
public:
    DashboardView();
    ~DashboardView() override = default;

    bool onCreate(lv_obj_t* parent) override;
    void onShow() override;
    void onDestroy() override;
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) override;

private:
    void setupLayout();
    void createCards();
    void showAppContextMenu(const std::string& appId, const std::string& appTitle);
    void hideContextMenu();

    static void cardEventCb(lv_event_t* e);
    static void appsShortcutEventCb(lv_event_t* e);
    static void backdropEventCb(lv_event_t* e);
    static void removeDashboardBtnCb(lv_event_t* e);
    static void toggleRailBtnCb(lv_event_t* e);
    static void closeMenuBtnCb(lv_event_t* e);

    std::vector<lv_obj_t*> m_cardObjs;
    std::vector<std::string> m_displayedAppIds;
    lv_obj_t* m_ctxMask;
    std::string m_selectedAppId;
    std::string m_selectedAppTitle;
    bool m_longPressConsumed;
    bool m_firstShow;
};

} // namespace ui
} // namespace cbdos
