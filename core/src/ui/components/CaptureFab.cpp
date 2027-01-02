#include "CaptureFab.hpp"
#include "cbdos/screen_capture.hpp"
#include "cbdos/notifications.hpp"
#include <cstdlib>

namespace cbdos {
namespace ui {

lv_obj_t* CaptureFab::s_btn = nullptr;
lv_obj_t* CaptureFab::s_lbl = nullptr;
bool CaptureFab::s_moved = false;
bool CaptureFab::s_longPressed = false;

void CaptureFab::eventCb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t* btn = (lv_obj_t*)lv_event_get_target(e);
    if (code == LV_EVENT_PRESSED) {
        s_moved = false;
        s_longPressed = false;
    } else if (code == LV_EVENT_PRESSING) {
        lv_indev_t* indev = lv_indev_active();
        if (!indev) return;
        lv_point_t v;
        lv_indev_get_vect(indev, &v);
        if (std::abs(v.x) + std::abs(v.y) == 0) return;
        if (!s_moved) {
            lv_point_t p;
            lv_indev_get_point(indev, &p);
        }
        s_moved = true;
        int32_t x = lv_obj_get_x(btn) + v.x;
        int32_t y = lv_obj_get_y(btn) + v.y;
        lv_display_t* d = lv_display_get_default();
        int32_t maxX = lv_display_get_horizontal_resolution(d) - lv_obj_get_width(btn);
        int32_t maxY = lv_display_get_vertical_resolution(d) - lv_obj_get_height(btn);
        if (x < 0) { x = 0; }
        if (x > maxX) { x = maxX; }
        if (y < 0) { y = 0; }
        if (y > maxY) { y = maxY; }
        lv_obj_set_pos(btn, x, y);
    } else if (code == LV_EVENT_LONG_PRESSED) {
        if (s_moved) return;
        s_longPressed = true;
        if (!cbdos::capture::isRecording()) {
            if (!cbdos::capture::startRecording()) {
                notifications::NotificationItem item;
                item.id = "screen_capture";
                item.title = "Grabacion no disponible";
                item.body = cbdos::capture::hasEncoder() ? "Captura en curso" : "Sin encoder en esta placa";
                item.sourceApp = "Captura";
                notifications::PushOptions opts;
                opts.showToast = true;
                notifications::NotificationCenter::getInstance().push(item, opts);
            } else {
                syncState();
            }
        }
    } else if (code == LV_EVENT_CLICKED) {
        if (s_moved || s_longPressed) return; // Fue un arrastre o pulsacion larga
        if (cbdos::capture::isRecording()) {
            cbdos::capture::stopRecording();
            return;
        }
        if (!cbdos::capture::requestScreenshot()) {
            notifications::NotificationItem item;
            item.id = "screen_capture";
            item.title = "Captura no disponible";
            item.body = cbdos::capture::hasEncoder() ? "Captura en curso" : "Sin encoder en esta placa";
            item.sourceApp = "Captura";
            notifications::PushOptions opts;
            opts.showToast = true;
            notifications::NotificationCenter::getInstance().push(item, opts);
        }
    }
}

void CaptureFab::setVisible(bool visible) {
    if (visible && !s_btn) {
        lv_obj_t* top = lv_layer_top();
        s_btn = lv_button_create(top);
        lv_obj_set_size(s_btn, 56, 56);
        lv_obj_set_style_radius(s_btn, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(s_btn, lv_color_hex(0xEF4444), 0);
        lv_obj_set_style_bg_opa(s_btn, LV_OPA_70, 0);
        lv_obj_set_style_border_width(s_btn, 0, 0);
        lv_obj_remove_flag(s_btn, LV_OBJ_FLAG_SCROLLABLE);
        s_lbl = lv_label_create(s_btn);
        lv_label_set_text(s_lbl, LV_SYMBOL_IMAGE);
        lv_obj_center(s_lbl);
        lv_display_t* d = lv_display_get_default();
        lv_obj_set_pos(s_btn,
                       lv_display_get_horizontal_resolution(d) - 76,
                       lv_display_get_vertical_resolution(d) - 140);
        lv_obj_add_event_cb(s_btn, eventCb, LV_EVENT_ALL, nullptr);
    }
    if (s_btn) {
        if (visible) lv_obj_remove_flag(s_btn, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_btn, LV_OBJ_FLAG_HIDDEN);
        syncState();
    }
}

void CaptureFab::syncState() {
    if (!s_btn || !lv_obj_is_valid(s_btn)) return;
    if (cbdos::capture::isRecording()) {
        lv_obj_set_style_bg_color(s_btn, lv_color_hex(0xDC2626), 0);
        lv_obj_set_style_bg_opa(s_btn, LV_OPA_COVER, 0);
        if (s_lbl && lv_obj_is_valid(s_lbl)) {
            lv_label_set_text(s_lbl, LV_SYMBOL_STOP);
        }
    } else {
        lv_obj_set_style_bg_color(s_btn, lv_color_hex(0xEF4444), 0);
        lv_obj_set_style_bg_opa(s_btn, LV_OPA_70, 0);
        if (s_lbl && lv_obj_is_valid(s_lbl)) {
            lv_label_set_text(s_lbl, LV_SYMBOL_IMAGE);
        }
    }
}

void CaptureFab::restore() {
    setVisible(cbdos::capture::isFloatingButtonEnabled());
}

} // namespace ui
} // namespace cbdos
