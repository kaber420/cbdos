#pragma once
#include <lvgl.h>
#include <vector>

namespace cbdos {
namespace ui {

class QuickSettingsPanel {
public:
    static void toggle();
    static void hide();
    static void refreshNotifications();
    static void refreshCaptureState();
    static bool isOpen() { return panelObj != nullptr && lv_obj_is_valid(panelObj); }

private:
    static lv_obj_t* panelObj;
    static lv_obj_t* s_prevFocused;
    static lv_obj_t* s_notifSection;
    static lv_obj_t* s_btnScreenRec;
    static lv_obj_t* s_lblScreenRec;
    static std::vector<lv_obj_t*> s_groupControls;

    static void registerControl(lv_obj_t* obj);
    static void key_esc_cb(lv_event_t* e);
    static void mask_click_cb(lv_event_t* e);
    static void volume_slider_cb(lv_event_t* e);
    static void brightness_slider_cb(lv_event_t* e);
    static void wifi_switch_cb(lv_event_t* e);
    static void ble_switch_cb(lv_event_t* e);
    static void capture_fab_switch_cb(lv_event_t* e);
    static void screen_rec_btn_cb(lv_event_t* e);
    static void radio_mode_dropdown_cb(lv_event_t* e);
};

} // namespace ui
} // namespace cbdos
