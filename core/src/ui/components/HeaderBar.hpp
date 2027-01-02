#pragma once
#include <lvgl.h>
#include <functional>
#include <string>
#include <vector>
#include "cbdos/theme.hpp"

namespace cbdos {
namespace ui {

enum class ViewMode;

enum class HeaderLayoutPolicy : uint8_t {
    Auto = 0,           // Wide Landscape -> SideBarDocked, Compact/Medium Landscape -> SideBarOverlay, Portrait -> TopBar
    TopBar = 1,         // Siempre barra superior horizontal
    SideBarDocked = 2,  // Siempre rail lateral izquierdo fijo
    SideBarOverlay = 3  // Siempre rail lateral ocultable sobre la app (100% pantalla)
};

enum class HeaderLayoutResolved : uint8_t {
    TopBar = 0,
    SideBarDocked = 1,
    SideBarOverlay = 2
};

struct RailItem {
    std::string id;
    std::string iconSource;   // ID de SystemIcons (ARGB8888 real), vacío = usa symbol
    std::string symbol;
    uint32_t accentColor = 0; // 0 = usa color por defecto del tema
    bool isRunning = false;   // App abierta (activa o en segundo plano) -> indicador estilo dock
    std::function<void()> onClick;
    std::function<void()> onLongPress;
};

class HeaderBar {
public:
    using ClickCallback = std::function<void()>;

    HeaderBar();
    ~HeaderBar();

    bool init(lv_obj_t* parent);
    void update();
    void updateNotificationBadge();
    void updatePrivacyIndicators();
    void updateRecordingIndicator();
    void updateKeyboardStatus();
    void updateBluetoothStatus();
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette);
    void setOnClickCallback(ClickCallback cb);
    void setRailItems(const std::vector<RailItem>& items);
    void setActiveRailItem(const std::string& id);
    void setTitle(const char* title);
    void showBackButton(bool show, ClickCallback onBack = nullptr, ClickCallback onForceClose = nullptr);
    void showWifi(bool show);
    void setRightAction(const char* label, ClickCallback onAction);
    void clearRightAction();
    void setOnTasksClick(ClickCallback cb);
    void setRunningAppsCount(int count);
    void setMode(ViewMode mode);
    void setLayoutMode(HeaderLayoutResolved layout, ViewMode mode);
    void setVisible(bool visible);

    HeaderLayoutResolved getLayoutMode() const { return m_layout; }
    int32_t getReservedWidth() const;

    void openOverlay();
    void closeOverlay();
    bool isOverlayOpen() const { return m_overlayOpen; }
    void setEdgeHandleVisible(bool visible);
    void bringOverlayControlsToFront();

    void setOnStaffPinRequestCallback(ClickCallback cb);

    lv_obj_t* getContainer() const { return m_container; }

private:
    static void eventHandler(lv_event_t* e);
    static void privacyBadgeEventHandler(lv_event_t* e);
    static void recordingBadgeEventHandler(lv_event_t* e);
    static void railItemEventHandler(lv_event_t* e);
    static void backBtnEventHandler(lv_event_t* e);
    static void backBtnTimerCallback(lv_timer_t* t);
    static void rightActionEventHandler(lv_event_t* e);
    static void tasksBtnEventHandler(lv_event_t* e);
    static void timerCallback(lv_timer_t* t);
    static void staffPinEventHandler(lv_event_t* e);
    static void staffPinTimerCallback(lv_timer_t* t);
    static void edgeHandleEventHandler(lv_event_t* e);
    static void backdropEventHandler(lv_event_t* e);
    static void containerGestureEventHandler(lv_event_t* e);
    static void overlayAutoHideCallback(lv_timer_t* t);

    void resetOverlayAutoHideTimer();
    void cancelOverlayAutoHideTimer();
    void rebuildRailButtons();
    void applyRailVisualStyle();
    void applyRailButtonStyle(lv_obj_t* btn, int32_t size, int32_t radius, bool active);
    void updateRailActiveState();
    void updateRailBottomVisibility();
    bool isSideBarLayout() const {
        return m_layout == HeaderLayoutResolved::SideBarDocked ||
               m_layout == HeaderLayoutResolved::SideBarOverlay;
    }

    struct RailButtonSlot {
        std::string id;
        std::string iconSource;
        std::string symbol;
        uint32_t accentColor = 0;
        bool isRunning = false;
        bool longPressTriggered = false;
        std::function<void()> onClick;
        std::function<void()> onLongPress;
        lv_obj_t* btn = nullptr;
        lv_obj_t* lbl = nullptr;
        lv_obj_t* iconImg = nullptr;
        lv_obj_t* runDot = nullptr;
    };

    lv_obj_t* m_parentScreen;
    lv_obj_t* m_container;
    lv_obj_t* m_leftBox;
    lv_obj_t* m_centerBox;
    lv_obj_t* m_rightBox;
    lv_obj_t* m_railSpacer;
    lv_obj_t* m_railDivider;
    lv_obj_t* m_railDividerBottom;
    lv_obj_t* m_railBottomBox;
    lv_obj_t* m_railMarker;
    lv_obj_t* m_overlayBackdrop;
    lv_obj_t* m_edgeHandle;
    lv_obj_t* m_edgePill;

    lv_obj_t* m_labelTitle;
    lv_obj_t* m_btnBack;
    lv_obj_t* m_lblBack;
    std::vector<RailButtonSlot> m_railSlots;
    std::string m_activeRailItemId;
    lv_obj_t* m_labelClock;
    lv_obj_t* m_labelEthernet;
    lv_obj_t* m_labelWifi;
    lv_obj_t* m_labelBell;
    lv_obj_t* m_badgeCam;
    lv_obj_t* m_badgeMic;
    lv_obj_t* m_badgeRec;
    lv_obj_t* m_labelBluetooth;
    lv_obj_t* m_labelKeyboard;
    lv_obj_t* m_btnRightAction;
    lv_obj_t* m_labelRightAction;
    lv_obj_t* m_btnTasks;
    lv_obj_t* m_labelTasks;

    lv_timer_t* m_timer;
    lv_timer_t* m_staffPinTimer;
    lv_timer_t* m_backLongPressTimer;
    lv_timer_t* m_overlayAutoHideTimer;

    bool m_backLongPressed;
    bool m_backVisible;
    bool m_barVisible;
    bool m_overlayOpen;
    bool m_edgeHandleAllowed;
    HeaderLayoutResolved m_layout;
    ViewMode m_viewMode;
    int32_t m_reservedWidth;

    ClickCallback m_onClickCb;
    ClickCallback m_onBackCb;
    ClickCallback m_onForceCloseCb;
    ClickCallback m_onRightActionCb;
    ClickCallback m_onStaffPinCb;
    ClickCallback m_onTasksClickCb;
    uint32_t m_lastUpdateMs;
};

} // namespace ui
} // namespace cbdos
