#pragma once
#include <lvgl.h>
#include <functional>
#include "cbdos/theme.hpp"

namespace cbdos {
namespace ui {

enum class ViewMode;

class HeaderBar {
public:
    using ClickCallback = std::function<void()>;

    HeaderBar();
    ~HeaderBar();

    bool init(lv_obj_t* parent);
    void update();
    void updateKeyboardStatus();
    void updateBluetoothStatus();
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette);
    void setOnClickCallback(ClickCallback cb);
    void setTitle(const char* title);
    void showBackButton(bool show, ClickCallback onBack = nullptr, ClickCallback onForceClose = nullptr);
    void showWifi(bool show);
    void setRightAction(const char* label, ClickCallback onAction);
    void clearRightAction();
    void setMode(ViewMode mode);

    void setOnStaffPinRequestCallback(ClickCallback cb);

    lv_obj_t* getContainer() const { return m_container; }

private:
    static void eventHandler(lv_event_t* e);
    static void backBtnEventHandler(lv_event_t* e);
    static void backBtnTimerCallback(lv_timer_t* t);
    static void rightActionEventHandler(lv_event_t* e);
    static void timerCallback(lv_timer_t* t);
    static void staffPinEventHandler(lv_event_t* e);
    static void staffPinTimerCallback(lv_timer_t* t);

    lv_obj_t* m_container;
    lv_obj_t* m_labelTitle;
    lv_obj_t* m_btnBack;
    lv_obj_t* m_labelClock;
    lv_obj_t* m_labelEthernet;
    lv_obj_t* m_labelWifi;
    lv_obj_t* m_labelBluetooth;
    lv_obj_t* m_labelKeyboard;
    lv_obj_t* m_btnRightAction;
    lv_obj_t* m_labelRightAction;
    lv_timer_t* m_timer;
    lv_timer_t* m_staffPinTimer;
    lv_timer_t* m_backLongPressTimer;
    bool m_backLongPressed;

    ClickCallback m_onClickCb;
    ClickCallback m_onBackCb;
    ClickCallback m_onForceCloseCb;
    ClickCallback m_onRightActionCb;
    ClickCallback m_onStaffPinCb;
    uint32_t m_lastUpdateMs;
};

} // namespace ui
} // namespace cbdos
