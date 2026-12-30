#include "PowerConfigView.hpp"
#include "UIManager.hpp"
#include "themes/DefaultTheme.h"
#include "PowerManager.hpp"
#include "../lang.hpp"
#include "cbdos/system.hpp"
#include <cstdio>

namespace cbdos {
namespace ui {

PowerConfigView::PowerConfigView()
    : BaseView(cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::CFG_SYS_POWER)) {
}

void PowerConfigView::screen_off_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        cbdos::system::PowerManager::getInstance().turnOffScreen();
        UIManager::showToast(cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_TOAST_SCR_OFF));
    }
}

void PowerConfigView::light_sleep_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        UIManager::showToast(cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_TOAST_LIGHT));
        cbdos::system::PowerManager::getInstance().enterLightSleep();
    }
}

void PowerConfigView::deep_sleep_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        UIManager::showToast(cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_TOAST_DEEP));
        cbdos::system::PowerManager::getInstance().enterDeepSleep();
    }
}

void PowerConfigView::restart_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        UIManager::showToast(cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_TOAST_RESTART));
        cbdos::system::PowerManager::getInstance().restart();
    }
}

void PowerConfigView::bootloader_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        // Overlay a pantalla completa en top layer para avisar claramente el modo
        lv_obj_t* top = lv_layer_top();
        lv_obj_t* mask = lv_obj_create(top);
        lv_obj_set_size(mask, LV_PCT(100), LV_PCT(100));
        lv_obj_set_pos(mask, 0, 0);
        lv_obj_set_style_bg_color(mask, lv_color_hex(0x070b12), 0);
        lv_obj_set_style_bg_opa(mask, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(mask, 0, 0);
        lv_obj_set_style_pad_all(mask, 16, 0);
        lv_obj_set_flex_flow(mask, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(mask, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        // Tarjeta central estilo Cyberdeck
        lv_obj_t* card = lv_obj_create(mask);
        lv_obj_set_width(card, LV_PCT(90));
        lv_obj_set_height(card, LV_SIZE_CONTENT);
        DefaultTheme::applyRaisedCard(card, 16);
        lv_obj_set_style_border_color(card, lv_color_hex(0x38bdf8), 0);
        lv_obj_set_style_border_width(card, 2, 0);
        lv_obj_set_style_pad_all(card, 20, 0);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        // Icono Download grande
        lv_obj_t* icon = lv_label_create(card);
        lv_label_set_text(icon, LV_SYMBOL_DOWNLOAD);
        lv_obj_set_style_text_color(icon, lv_color_hex(0x38bdf8), 0);
        lv_obj_set_style_text_font(icon, &lv_font_montserrat_24, 0);
        lv_obj_set_style_margin_bottom(icon, 12, 0);

        // Título: MODO BOOTLOADER
        lv_obj_t* title = lv_label_create(card);
        lv_label_set_text(title, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_BOOTLOADER_TITLE));
        lv_obj_set_style_text_color(title, lv_color_hex(0xffffff), 0);
        lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
        lv_obj_set_style_margin_bottom(title, 8, 0);

        // Descripción: Esperando nuevo firmware por USB (esptool)...
        lv_obj_t* desc = lv_label_create(card);
        lv_label_set_text(desc, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_BOOTLOADER_DESC));
        lv_obj_set_style_text_color(desc, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_font(desc, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_align(desc, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_margin_bottom(desc, 14, 0);

        // Badge inferior: Puerto USB activo · Pulsa RST para salir
        lv_obj_t* hint = lv_label_create(card);
        lv_label_set_text(hint, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_BOOTLOADER_HINT));
        lv_obj_set_style_text_color(hint, lv_color_hex(0xfb8500), 0);
        lv_obj_set_style_text_font(hint, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);

        // Forzar renderizado y refresco inmediato en el frame buffer
        lv_obj_invalidate(mask);
        lv_refr_now(NULL);

        // Temporizador diferido breve para permitir que el DMA termine la transferencia del frame completo al panel
        lv_timer_t* t = lv_timer_create([](lv_timer_t* timer) {
            lv_timer_delete(timer);
            cbdos::system::restartToBootloader();
        }, 300, nullptr);
        lv_timer_set_repeat_count(t, 1);
    }
}

void PowerConfigView::timeout_dropdown_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        lv_obj_t* dd = (lv_obj_t*)lv_event_get_target(e);
        uint16_t sel = lv_dropdown_get_selected(dd);
        uint32_t timeoutSec = 0;
        
        switch (sel) {
            case 0: timeoutSec = 0; break;     // Desactivado
            case 1: timeoutSec = 60; break;    // 1 Minuto
            case 2: timeoutSec = 180; break;   // 3 Minutos
            case 3: timeoutSec = 300; break;   // 5 Minutos
            case 4: timeoutSec = 600; break;   // 10 Minutos
            default: timeoutSec = 60; break;
        }

        cbdos::system::PowerManager::getInstance().setIdleTimeoutSec(timeoutSec);
        if (timeoutSec == 0) {
            UIManager::showToast(cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_TOAST_TOUT_OFF));
        } else {
            char msg[64];
            snprintf(msg, sizeof(msg), cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_TOAST_TOUT_ON), (unsigned int)(timeoutSec / 60));
            UIManager::showToast(msg);
        }
    }
}

bool PowerConfigView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_container, 8, 0);
    lv_obj_set_style_pad_row(m_container, 12, 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);

    // ─── SECCIÓN 1: Controles de Inactividad ───
    lv_obj_t* sec1Lbl = lv_label_create(m_container);
    lv_label_set_text(sec1Lbl, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_SEC1));
    lv_obj_set_style_text_color(sec1Lbl, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(sec1Lbl, &lv_font_montserrat_14, 0);

    lv_obj_t* cardTout = lv_obj_create(m_container);
    lv_obj_set_width(cardTout, lv_pct(100));
    DefaultTheme::applyRaisedCard(cardTout, 12);
    lv_obj_set_style_pad_all(cardTout, 14, 0);
    lv_obj_set_flex_flow(cardTout, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(cardTout, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* lblTout = lv_label_create(cardTout);
    lv_label_set_text(lblTout, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_TIMEOUT));
    lv_obj_set_style_text_color(lblTout, DefaultTheme::getTextColor(), 0);

    lv_obj_t* ddTout = lv_dropdown_create(cardTout);
    lv_dropdown_set_options(ddTout, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_TIMEOUTS));

    uint32_t currentSec = cbdos::system::PowerManager::getInstance().getIdleTimeoutSec();
    uint16_t currentIdx = 1; // 1 min por defecto
    if (currentSec == 0) currentIdx = 0;
    else if (currentSec == 60) currentIdx = 1;
    else if (currentSec == 180) currentIdx = 2;
    else if (currentSec == 300) currentIdx = 3;
    else if (currentSec == 600) currentIdx = 4;

    lv_dropdown_set_selected(ddTout, currentIdx);
    lv_obj_add_event_cb(ddTout, timeout_dropdown_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // ─── SECCIÓN 2: Acciones Directas de Energía ───
    lv_obj_t* sec2Lbl = lv_label_create(m_container);
    lv_label_set_text(sec2Lbl, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_SEC2));
    lv_obj_set_style_text_color(sec2Lbl, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(sec2Lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_margin_top(sec2Lbl, 10, 0);

    // Botón 1: Apagar Pantalla (Mantener tareas de fondo)
    lv_obj_t* btnScreenOff = lv_button_create(m_container);
    lv_obj_set_width(btnScreenOff, lv_pct(100));
    lv_obj_set_height(btnScreenOff, 54);
    DefaultTheme::applyButton(btnScreenOff, 14);
    lv_obj_add_event_cb(btnScreenOff, screen_off_btn_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_set_flex_flow(btnScreenOff, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btnScreenOff, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(btnScreenOff, 16, 0);

    lv_obj_t* iconScrOff = lv_label_create(btnScreenOff);
    lv_label_set_text(iconScrOff, LV_SYMBOL_EYE_CLOSE);
    lv_obj_set_style_text_color(iconScrOff, lv_color_hex(0x00e5ff), 0);
    lv_obj_set_style_margin_right(iconScrOff, 12, 0);

    lv_obj_t* lblScrOff = lv_label_create(btnScreenOff);
    lv_label_set_text(lblScrOff, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_BTN_SCR_OFF));
    lv_obj_set_style_text_color(lblScrOff, DefaultTheme::getTextColor(), 0);

    // Botón 2: Suspensión (Light Sleep)
    lv_obj_t* btnLightSleep = lv_button_create(m_container);
    lv_obj_set_width(btnLightSleep, lv_pct(100));
    lv_obj_set_height(btnLightSleep, 54);
    DefaultTheme::applyButton(btnLightSleep, 14);
    lv_obj_add_event_cb(btnLightSleep, light_sleep_btn_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_set_flex_flow(btnLightSleep, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btnLightSleep, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(btnLightSleep, 16, 0);

    lv_obj_t* iconLight = lv_label_create(btnLightSleep);
    lv_label_set_text(iconLight, LV_SYMBOL_PAUSE);
    lv_obj_set_style_text_color(iconLight, lv_color_hex(0xa78bfa), 0);
    lv_obj_set_style_margin_right(iconLight, 12, 0);

    lv_obj_t* lblLight = lv_label_create(btnLightSleep);
    lv_label_set_text(lblLight, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_BTN_LIGHT));
    lv_obj_set_style_text_color(lblLight, DefaultTheme::getTextColor(), 0);

    // Botón 3: Suspensión Profunda (Deep Sleep - LP Core)
    lv_obj_t* btnDeepSleep = lv_button_create(m_container);
    lv_obj_set_width(btnDeepSleep, lv_pct(100));
    lv_obj_set_height(btnDeepSleep, 54);
    DefaultTheme::applyButton(btnDeepSleep, 14);
    lv_obj_add_event_cb(btnDeepSleep, deep_sleep_btn_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_set_flex_flow(btnDeepSleep, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btnDeepSleep, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(btnDeepSleep, 16, 0);

    lv_obj_t* iconDeep = lv_label_create(btnDeepSleep);
    lv_label_set_text(iconDeep, LV_SYMBOL_POWER);
    lv_obj_set_style_text_color(iconDeep, lv_color_hex(0xef4444), 0);
    lv_obj_set_style_margin_right(iconDeep, 12, 0);

    lv_obj_t* lblDeep = lv_label_create(btnDeepSleep);
    lv_label_set_text(lblDeep, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_BTN_DEEP));
    lv_obj_set_style_text_color(lblDeep, DefaultTheme::getTextColor(), 0);

    // Botón 4: Reiniciar Sistema
    lv_obj_t* btnRestart = lv_button_create(m_container);
    lv_obj_set_width(btnRestart, lv_pct(100));
    lv_obj_set_height(btnRestart, 54);
    DefaultTheme::applyButton(btnRestart, 14);
    lv_obj_add_event_cb(btnRestart, restart_btn_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_set_flex_flow(btnRestart, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btnRestart, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(btnRestart, 16, 0);

    lv_obj_t* iconRst = lv_label_create(btnRestart);
    lv_label_set_text(iconRst, LV_SYMBOL_REFRESH);
    lv_obj_set_style_text_color(iconRst, lv_color_hex(0xfb8500), 0);
    lv_obj_set_style_margin_right(iconRst, 12, 0);

    lv_obj_t* lblRst = lv_label_create(btnRestart);
    lv_label_set_text(lblRst, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_BTN_RESTART));
    lv_obj_set_style_text_color(lblRst, DefaultTheme::getTextColor(), 0);

    // Botón 5: Reiniciar en Modo Bootloader (Flasheo)
    lv_obj_t* btnBootloader = lv_button_create(m_container);
    lv_obj_set_width(btnBootloader, lv_pct(100));
    lv_obj_set_height(btnBootloader, 54);
    DefaultTheme::applyButton(btnBootloader, 14);
    lv_obj_add_event_cb(btnBootloader, bootloader_btn_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_set_flex_flow(btnBootloader, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btnBootloader, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(btnBootloader, 16, 0);

    lv_obj_t* iconBoot = lv_label_create(btnBootloader);
    lv_label_set_text(iconBoot, LV_SYMBOL_DOWNLOAD);
    lv_obj_set_style_text_color(iconBoot, lv_color_hex(0x38bdf8), 0);
    lv_obj_set_style_margin_right(iconBoot, 12, 0);

    lv_obj_t* lblBoot = lv_label_create(btnBootloader);
    lv_label_set_text(lblBoot, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::PWR_BTN_BOOTLOADER));
    lv_obj_set_style_text_color(lblBoot, DefaultTheme::getTextColor(), 0);

    return true;
}

} // namespace ui
} // namespace cbdos
