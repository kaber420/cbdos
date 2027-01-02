#include "DefaultTheme.h"
#include "../ThemeEngine.hpp"

lv_color_t DefaultTheme::getBgColor() {
    return cbdos::ui::ThemeEngine::getInstance().colorBg();
}

lv_color_t DefaultTheme::getPrimaryAccent() {
    return cbdos::ui::ThemeEngine::getInstance().colorPrimary();
}

lv_color_t DefaultTheme::getSecondaryAccent() {
    return cbdos::ui::ThemeEngine::getInstance().colorSecondary();
}

lv_color_t DefaultTheme::getTextColor() {
    return cbdos::ui::ThemeEngine::getInstance().colorTextPrimary();
}

lv_color_t DefaultTheme::getMutedTextColor() {
    return cbdos::ui::ThemeEngine::getInstance().colorTextSecondary();
}

void DefaultTheme::disableScroll(lv_obj_t* obj) {
    if(!obj) return;
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(obj, LV_SCROLLBAR_MODE_OFF);
}

void DefaultTheme::applyFlatBg(lv_obj_t* obj) {
    if(!obj) return;
    auto& te = cbdos::ui::ThemeEngine::getInstance();
    lv_obj_set_style_bg_color(obj, te.colorBg(), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    // Herencia: todo label/hijo sin color propio queda legible sobre el tema activo
    lv_obj_set_style_text_color(obj, te.colorTextPrimary(), 0);
    disableScroll(obj);
}

void DefaultTheme::applyRaisedCard(lv_obj_t* obj, int32_t radius) {
    if(!obj) return;
    disableScroll(obj);
    auto& te = cbdos::ui::ThemeEngine::getInstance();
    
    // Fondo y opacidad dinámicos según ThemeEngine y SurfaceStyle
    lv_obj_set_style_bg_color(obj, te.colorPanel(), 0);
    lv_obj_set_style_bg_opa(obj, te.panelOpa(), 0);
    lv_obj_set_style_radius(obj, radius, 0);
    
    // Borde nítido para resaltar los bordes sobre el wallpaper
    lv_obj_set_style_border_color(obj, te.colorPanelBorder(), 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);

    // Texto heredable: mantiene contraste en temas claros y oscuros
    lv_obj_set_style_text_color(obj, te.colorTextPrimary(), 0);
}

void DefaultTheme::applySunkenCard(lv_obj_t* obj, int32_t radius) {
    if(!obj) return;
    disableScroll(obj);
    auto& te = cbdos::ui::ThemeEngine::getInstance();
    
    // Tono hendido dinámico según tema y SurfaceStyle
    lv_obj_set_style_bg_color(obj, te.colorSunkenBg(), 0);
    lv_obj_set_style_bg_opa(obj, te.sunkenOpa(), 0);
    lv_obj_set_style_radius(obj, radius, 0);
    
    // Bisel interno nítido
    lv_obj_set_style_border_color(obj, te.colorPanelBorder(), 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);

    // Texto heredable
    lv_obj_set_style_text_color(obj, te.colorTextPrimary(), 0);

    lv_obj_set_style_bg_color(obj, te.colorButtonPressed(), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(obj, LV_OPA_90, LV_STATE_PRESSED);
}

void DefaultTheme::applyButton(lv_obj_t* obj, int32_t radius) {
    if(!obj) return;
    auto& te = cbdos::ui::ThemeEngine::getInstance();
    applyRaisedCard(obj, radius);

    // Asegura herencia tambien en el boton (sobreescribe cualquier default LVGL)
    lv_obj_set_style_text_color(obj, te.colorTextPrimary(), 0);

    // Estado presionado con feedback visual luminoso
    lv_obj_set_style_bg_color(obj, te.colorButtonPressed(), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(obj, LV_OPA_90, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(obj, te.colorAccent(), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(obj, 1, LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(obj, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_text_color(obj, te.colorTextPrimary(), LV_STATE_PRESSED);
}

void DefaultTheme::applyTextArea(lv_obj_t* obj, int32_t radius) {
    auto& te = cbdos::ui::ThemeEngine::getInstance();
    applyRaisedCard(obj, radius);
    lv_obj_set_style_text_color(obj, te.colorTextPrimary(), LV_PART_MAIN);
    lv_obj_set_style_text_color(obj, te.colorTextSecondary(), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_bg_color(obj, te.colorAccent(), LV_PART_CURSOR);
    lv_obj_set_style_border_color(obj, te.colorAccent(), LV_STATE_FOCUSED);
}

