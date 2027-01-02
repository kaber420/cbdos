#pragma once
#include "cbdos/ui.hpp"
#include "ThemeEngine.hpp"
#include "components/HeaderBar.hpp"
#include "components/QuickSettingsPanel.hpp"
#include "desktop/BaseView.hpp"
#include <memory>
#include <vector>
#include <functional>
#include <atomic>
#include <string>
#include <lvgl.h>

namespace cbdos {
namespace ui {

struct KeyboardOptions {
    bool autoCloseOnSubmit = true;
    std::function<void(const char*)> onSubmit = nullptr;
    lv_obj_t* nextFocusTarget = nullptr;
    std::function<void(bool visible, int32_t height)> onVisibilityChanged = nullptr;
};

class UIManager {
public:
    static UIManager& getInstance();

    bool init(lv_obj_t* rootScreen = nullptr);
    void update();

    void pushView(std::shared_ptr<BaseView> view);
    void popView(bool forceClose = false);
    void switchView(std::shared_ptr<BaseView> view);
    std::shared_ptr<BaseView> getCurrentView() const;
    std::shared_ptr<BaseView> getViewByAppId(const std::string& appId) const;
    std::vector<std::string> getRunningAppIds() const;
    std::string getActiveAppId() const;
    void showRunningAppsMenu();
    void closeApp(const std::string& appId, bool reopenMenu = false);

    void openDashboard();
    void openAppDrawer();
    void openTableHubKds();
    void openTableHubTabletop();
    void launchApp(const std::string& appId, const std::string& arg = "");
    void toggleQuickSettings() { closeKeyboard(); QuickSettingsPanel::toggle(); }
    bool isQuickSettingsOpen() const { return QuickSettingsPanel::isOpen(); }
    void showNotification(const char* message, uint32_t durationMs = 3000);
    static void showToast(const char* message, uint32_t durationMs = 2500) { getInstance().showNotification(message, durationMs); }
    static void attachKeyboard(lv_obj_t* ta, const KeyboardOptions& opts = {});
    static void openKeyboard(lv_obj_t* ta, bool forceVirtual = false);
    static void closeKeyboard();
    static lv_obj_t* getActiveKeyboard();

    HeaderBar& getHeaderBar() { return m_headerBar; }
    lv_obj_t* getContentContainer() const { return m_contentContainer; }
    void applyViewMode(ViewMode mode);

    void setHeaderLayoutPolicy(HeaderLayoutPolicy policy);
    void requestHeaderLayoutPolicy(HeaderLayoutPolicy policy); // Thread-safe (consola/MQTT/tareas)
    HeaderLayoutPolicy getHeaderLayoutPolicy() const { return m_headerLayoutPolicy; }
    HeaderLayoutResolved getResolvedHeaderLayout() const { return m_headerLayoutResolved; }
    void returnToRootView();

private:
    UIManager();
    ~UIManager() = default;
    UIManager(const UIManager&) = delete;
    UIManager& operator=(const UIManager&) = delete;

    void syncOrientation(ViewOrientation orientation);
    HeaderLayoutResolved resolveHeaderLayout() const;
    void rebuildHeaderRail();
    void updateHeaderForStack();
    void updatePrivacyPill();
    static void focusTargetDeleteCb(lv_event_t* e);
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette);

    lv_obj_t* m_rootScreen;
    lv_obj_t* m_contentContainer;
    lv_obj_t* m_privacyPill;
    lv_obj_t* m_privacyPillLabel;
    HeaderBar m_headerBar;
    HeaderLayoutPolicy m_headerLayoutPolicy;
    HeaderLayoutResolved m_headerLayoutResolved;
    ViewMode m_currentViewMode;
    std::atomic<int8_t> m_pendingHeaderLayoutPolicy;

    std::vector<std::shared_ptr<BaseView>> m_viewStack;
    std::vector<lv_obj_t*> m_focusStack;
    std::vector<std::shared_ptr<BaseView>> m_backgroundViews; // apps minimizadas (Home)
    bool m_initialized;
};

} // namespace ui
} // namespace cbdos
