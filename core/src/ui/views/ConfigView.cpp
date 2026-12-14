#include "ConfigView.hpp"
#include "PowerConfigView.hpp"
#include "NetworkManagerView.hpp"
#include "WallpaperConfigView.hpp"
#include "StorageConfigView.hpp"
#include "TimeConfigView.hpp"
#include "SecurityConfigView.hpp"
#include "../modals/DiagnosticsModal.hpp"
#include "../modals/AboutModal.hpp"
#include "../modals/LanguageModal.hpp"
#include "../modals/UsbModal.hpp"
#include "../UIManager.hpp"
#include "../UiMetrics.hpp"
#include "../themes/DefaultTheme.h"
#include "cbdos/config_manager.hpp"
#include "cbdos/usb_manager.hpp"
#include "cbdos/security.hpp"
#include "cbdos/system.hpp"
#include "cbdos/language.hpp"
#include <cstdio>
#include <string>

namespace cbdos {
namespace ui {

lv_timer_t* ConfigView::s_nvsTimer = nullptr;
uint32_t ConfigView::s_nvsStartTime = 0;
lv_obj_t* ConfigView::s_nvsBar = nullptr;
lv_obj_t* ConfigView::s_nvsSubLabel = nullptr;
lv_obj_t* ConfigView::s_headerLayoutSubLabel = nullptr;
lv_obj_t* ConfigView::s_headerLayoutModalMask = nullptr;

static const char* headerLayoutPolicyLabel(HeaderLayoutPolicy policy, bool isEnglish) {
    switch (policy) {
        case HeaderLayoutPolicy::TopBar:
            return isEnglish ? "Top Bar" : "Barra Superior";
        case HeaderLayoutPolicy::SideBarDocked:
            return isEnglish ? "Docked SideBar" : "Barra Lateral Fija";
        case HeaderLayoutPolicy::SideBarOverlay:
            return isEnglish ? "Overlay SideBar (Gesture)" : "Barra Lateral Ocultable";
        case HeaderLayoutPolicy::Auto:
        default:
            return isEnglish ? "Auto (Adaptive)" : "Auto (Adaptativa)";
    }
}

ConfigView::ConfigView()
    : BaseView(cbdos::lang::tr(cbdos::lang::StrId::STR_CFG_TITLE)) {
}

void ConfigView::onDestroy() {
    cancel_nvs_reset();
    hideHeaderLayoutModal();
    s_headerLayoutSubLabel = nullptr;
    BaseView::onDestroy();
}

void ConfigView::hideHeaderLayoutModal() {
    if (s_headerLayoutModalMask && lv_obj_is_valid(s_headerLayoutModalMask)) {
        lv_obj_delete_async(s_headerLayoutModalMask);
        s_headerLayoutModalMask = nullptr;
    }
}

void ConfigView::showHeaderLayoutModal() {
    hideHeaderLayoutModal();

    const bool isEnglish = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    const auto metrics = UiMetrics::current();
    const auto currentPolicy = UIManager::getInstance().getHeaderLayoutPolicy();

    s_headerLayoutModalMask = lv_obj_create(lv_layer_top());
    lv_obj_set_size(s_headerLayoutModalMask, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(s_headerLayoutModalMask, 0, 0);
    lv_obj_set_style_bg_color(s_headerLayoutModalMask, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s_headerLayoutModalMask, LV_OPA_80, 0);
    lv_obj_set_style_border_width(s_headerLayoutModalMask, 0, 0);
    lv_obj_set_style_pad_all(s_headerLayoutModalMask, 10, 0);

    lv_obj_t* card = lv_obj_create(s_headerLayoutModalMask);
    applyAdaptiveModalSize(card, metrics, 420, 560);
    DefaultTheme::applyRaisedCard(card, 16);
    lv_obj_center(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(card, 16, 0);
    lv_obj_set_style_pad_row(card, 8, 0);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* title = lv_label_create(card);
    lv_label_set_text(title, isEnglish ? "System Bar Layout" : "Barra del Sistema");
    lv_obj_set_style_text_color(title, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);

    const HeaderLayoutPolicy policies[4] = {
        HeaderLayoutPolicy::Auto,
        HeaderLayoutPolicy::TopBar,
        HeaderLayoutPolicy::SideBarDocked,
        HeaderLayoutPolicy::SideBarOverlay
    };

    for (int i = 0; i < 4; ++i) {
        const HeaderLayoutPolicy pol = policies[i];
        const bool selected = (pol == currentPolicy);

        lv_obj_t* opt = lv_button_create(card);
        lv_obj_set_width(opt, lv_pct(100));
        lv_obj_set_height(opt, 46);
        DefaultTheme::applyButton(opt, 12);
        lv_obj_set_user_data(opt, (void*)(intptr_t)static_cast<uint8_t>(pol));
        lv_obj_add_event_cb(opt, [](lv_event_t* e) {
            lv_obj_t* btn = (lv_obj_t*)lv_event_get_target(e);
            if (!btn) return;
            uint8_t raw = (uint8_t)(intptr_t)lv_obj_get_user_data(btn);
            HeaderLayoutPolicy next = (raw <= 3) ? static_cast<HeaderLayoutPolicy>(raw) : HeaderLayoutPolicy::Auto;
            hideHeaderLayoutModal();

            UIManager::getInstance().setHeaderLayoutPolicy(next);

            const bool en = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
            const char* label = headerLayoutPolicyLabel(next, en);
            if (s_headerLayoutSubLabel && lv_obj_is_valid(s_headerLayoutSubLabel)) {
                lv_label_set_text(s_headerLayoutSubLabel, label);
            }
            UIManager::showToast(label, 1800);
        }, LV_EVENT_CLICKED, nullptr);
        lv_obj_set_flex_flow(opt, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(opt, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_left(opt, 14, 0);
        lv_obj_set_style_pad_right(opt, 14, 0);

        lv_obj_t* nameLbl = lv_label_create(opt);
        lv_label_set_text(nameLbl, headerLayoutPolicyLabel(pol, isEnglish));
        lv_obj_set_style_text_color(nameLbl, DefaultTheme::getTextColor(), 0);
        lv_obj_set_style_text_font(nameLbl, &lv_font_montserrat_14, 0);

        lv_obj_t* checkLbl = lv_label_create(opt);
        lv_label_set_text(checkLbl, selected ? LV_SYMBOL_OK : "");
        if (selected) {
            lv_obj_set_style_text_color(checkLbl, DefaultTheme::getPrimaryAccent(), 0);
            lv_obj_set_style_text_font(checkLbl, &lv_font_montserrat_14, 0);
        }
    }

    lv_obj_t* btnClose = lv_button_create(card);
    lv_obj_set_size(btnClose, lv_pct(100), 38);
    DefaultTheme::applyButton(btnClose, 10);
    lv_obj_add_event_cb(btnClose, [](lv_event_t* e) {
        (void)e;
        hideHeaderLayoutModal();
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* lblClose = lv_label_create(btnClose);
    lv_label_set_text(lblClose, isEnglish ? "Close" : "Cerrar");
    lv_obj_set_style_text_color(lblClose, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(lblClose, &lv_font_montserrat_14, 0);
    lv_obj_center(lblClose);
}

void ConfigView::cancel_nvs_reset() {
    if (s_nvsTimer) {
        lv_timer_delete(s_nvsTimer);
        s_nvsTimer = nullptr;
    }
    s_nvsStartTime = 0;
    if (s_nvsBar && lv_obj_is_valid(s_nvsBar)) {
        lv_bar_set_value(s_nvsBar, 0, LV_ANIM_OFF);
    }
    if (s_nvsSubLabel && lv_obj_is_valid(s_nvsSubLabel)) {
        lv_label_set_text(s_nvsSubLabel, cbdos::lang::tr(cbdos::lang::StrId::STR_CFG_RESET_NVS_SUB));
    }
}

void ConfigView::nvs_timer_cb(lv_timer_t* timer) {
    (void)timer;
    if (!s_nvsStartTime) return;
    
    uint32_t elapsed = lv_tick_elaps(s_nvsStartTime);
    if (elapsed < 3000) {
        int32_t progress = (elapsed * 100) / 3000;
        if (s_nvsBar && lv_obj_is_valid(s_nvsBar)) {
            lv_bar_set_value(s_nvsBar, progress, LV_ANIM_OFF);
        }
        if (s_nvsSubLabel && lv_obj_is_valid(s_nvsSubLabel)) {
            float rem = (3000.0f - (float)elapsed) / 1000.0f;
            if (rem < 0.0f) rem = 0.0f;
            char buf[48];
            snprintf(buf, sizeof(buf), cbdos::lang::tr(cbdos::lang::StrId::STR_CFG_RESET_COUNTDOWN), rem);
            lv_label_set_text(s_nvsSubLabel, buf);
        }
    } else {
        cancel_nvs_reset();
        ConfigManager::getInstance().clearAllNvs();
        // clearAllNvs borra tambien lang -> re-fijar idioma actual para no perderlo
        cbdos::lang::setLanguage(cbdos::lang::getLanguage());
        UIManager::showToast(cbdos::lang::tr(cbdos::lang::StrId::STR_CFG_NVS_CLEARED));
    }
}

void ConfigView::nvs_btn_event_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    
    if (code == LV_EVENT_PRESSED) {
        s_nvsStartTime = lv_tick_get();
        if (s_nvsTimer) {
            lv_timer_delete(s_nvsTimer);
        }
        s_nvsTimer = lv_timer_create(nvs_timer_cb, 50, NULL);
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        cancel_nvs_reset();
    } else if (code == LV_EVENT_DELETE) {
        cancel_nvs_reset();
        s_nvsBar = nullptr;
        s_nvsSubLabel = nullptr;
    }
}

void ConfigView::btn_event_cb(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * btn = (lv_obj_t *)lv_event_get_target(e);
    
    if (code == LV_EVENT_CLICKED) {
        int id = (int)(intptr_t)lv_obj_get_user_data(btn);
        if (id == 1) {
            UIManager::getInstance().pushView(std::make_shared<NetworkManagerView>());
        } else if (id == 2) {
            UIManager::getInstance().pushView(std::make_shared<StorageConfigView>());
        } else if (id == 3) {
            UIManager::getInstance().pushView(std::make_shared<TimeConfigView>());
        } else if (id == 4) {
            UIManager::getInstance().pushView(std::make_shared<PowerConfigView>());
        } else if (id == 5) {
            UIManager::getInstance().pushView(std::make_shared<WallpaperConfigView>());
        } else if (id == 6) {
            DiagnosticsModal::show();
        } else if (id == 8) {
            AboutModal::show();
        } else if (id == 9) {
            // Selector modal de modo USB de sistema (HID / FIDO2 / HOST)
            UsbModal::show();
        } else if (id == 10) {
            // Selector de idioma: abre modal con ES/EN y marca en el actual.
            LanguageModal::show();
        } else if (id == 11) {
            UIManager::getInstance().pushView(std::make_shared<SecurityConfigView>());
        } else if (id == 12) {
            showHeaderLayoutModal();
        }
    }
}

bool ConfigView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    // Contenedor principal scrollable
    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_container, 8, 0);
    lv_obj_set_style_pad_bottom(m_container, 24, 0);
    lv_obj_set_style_pad_row(m_container, 10, 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_scrollbar_mode(m_container, LV_SCROLLBAR_MODE_AUTO);

    struct OptionItem {
        const char* title;
        const char* subtitle;
        int id;
    };

    using cbdos::lang::tr;
    using cbdos::lang::StrId;
    const auto lockPol = cbdos::security::LockService::getInstance().getPolicy();
    const char* secSub = (lockPol == cbdos::security::LockPolicy::Disabled)   ? tr(StrId::STR_SEC_POLICY_DISABLED)
                       : (lockPol == cbdos::security::LockPolicy::Lockscreen) ? tr(StrId::STR_SEC_POLICY_LOCKSCREEN)
                                                                              : tr(StrId::STR_SEC_POLICY_SETTINGS);

    OptionItem options[] = {
        {tr(StrId::STR_CFG_SYS_POWER), tr(StrId::STR_CFG_SYS_POWER_SUB), 4},
        {tr(StrId::STR_SEC_POLICY_TITLE), secSub, 11},
        {tr(StrId::STR_CFG_NET), tr(StrId::STR_CFG_NET_SUB), 1},
        {tr(StrId::STR_CFG_DATETIME), tr(StrId::STR_CFG_DATETIME_SUB), 3},
        {tr(StrId::STR_CFG_STORAGE), tr(StrId::STR_CFG_STORAGE_SUB), 2},
        {tr(StrId::STR_CFG_WALLPAPER), tr(StrId::STR_CFG_WALLPAPER_SUB), 5},
        {tr(StrId::STR_CFG_SYSTEM), tr(StrId::STR_CFG_SYSTEM_SUB), 6},
        {tr(StrId::STR_CFG_ABOUT), tr(StrId::STR_CFG_ABOUT_SUB), 8},
        {tr(StrId::STR_CFG_RESET_NVS), tr(StrId::STR_CFG_RESET_NVS_SUB), 7}
    };

    // Fila de modo USB de sistema (se dibuja aparte por subtítulo dinámico)
    const auto bootMode = cbdos::usb::UsbManager::getInstance().getBootMode();
    const char* usbSub = (bootMode == cbdos::usb::UsbMode::Hid)  ? tr(StrId::STR_CFG_USB_HID_SUB)
                       : (bootMode == cbdos::usb::UsbMode::Fido) ? tr(StrId::STR_CFG_USB_SUB_FIDO)
                       : (bootMode == cbdos::usb::UsbMode::Cdc)  ? tr(StrId::STR_CFG_USB_SUB_CDC)
                                                                 : tr(StrId::STR_CFG_USB_HOST_SUB);

    // Fila de idioma (id 10): subtitulo dinamico segun idioma actual
    const bool isEnglish = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    const char* langSub = isEnglish ? tr(StrId::STR_CFG_LANG_SUB_EN)
                                    : tr(StrId::STR_CFG_LANG_SUB_ES);


    for (size_t i = 0; i < sizeof(options) / sizeof(options[0]); i++) {
        lv_obj_t* card = lv_button_create(m_container);
        lv_obj_set_width(card, lv_pct(100));
        lv_obj_set_height(card, 60);
        DefaultTheme::applyButton(card, 14);
        lv_obj_set_user_data(card, (void*)(intptr_t)options[i].id);


        if (options[i].id == 7) {
            lv_obj_add_event_cb(card, nvs_btn_event_cb, LV_EVENT_ALL, NULL);
        } else {
            lv_obj_add_event_cb(card, btn_event_cb, LV_EVENT_CLICKED, NULL);
        }

        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_left(card, 16, 0);
        lv_obj_set_style_pad_right(card, 16, 0);
        lv_obj_set_style_pad_top(card, 8, 0);
        lv_obj_set_style_pad_bottom(card, 8, 0);

        // Texto (Título + Subtítulo)
        lv_obj_t* textCont = lv_obj_create(card);
        lv_obj_set_flex_grow(textCont, 1);
        lv_obj_set_style_bg_opa(textCont, 0, 0);
        lv_obj_set_style_border_width(textCont, 0, 0);
        lv_obj_set_flex_flow(textCont, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(textCont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_all(textCont, 0, 0);
        lv_obj_set_style_pad_row(textCont, 2, 0);
        lv_obj_remove_flag(textCont, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* titleLbl = lv_label_create(textCont);
        lv_label_set_text(titleLbl, options[i].title);
        lv_obj_set_style_text_color(titleLbl, DefaultTheme::getTextColor(), 0);
        lv_obj_set_style_text_font(titleLbl, &lv_font_montserrat_16, 0);

        lv_obj_t* subLbl = lv_label_create(textCont);
        lv_label_set_text(subLbl, options[i].subtitle);
        lv_obj_set_style_text_color(subLbl, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_font(subLbl, &lv_font_montserrat_12, 0);

        // Icono a la derecha
        lv_obj_t* iconRight = lv_label_create(card);
        if (options[i].id == 7) {
            lv_label_set_text(iconRight, LV_SYMBOL_TRASH);
            lv_obj_set_style_text_color(iconRight, lv_color_hex(0xEF4444), 0);
        } else {
            lv_label_set_text(iconRight, LV_SYMBOL_RIGHT);
            lv_obj_set_style_text_color(iconRight, DefaultTheme::getMutedTextColor(), 0);
        }
        lv_obj_set_style_text_font(iconRight, &lv_font_montserrat_14, 0);

        // Barra para Reset NVS
        if (options[i].id == 7) {
            s_nvsSubLabel = subLbl;

            lv_obj_t* bar = lv_bar_create(card);
            s_nvsBar = bar;
            lv_obj_add_flag(bar, LV_OBJ_FLAG_FLOATING);
            lv_bar_set_range(bar, 0, 100);
            lv_bar_set_value(bar, 0, LV_ANIM_OFF);
            lv_obj_set_size(bar, lv_pct(100), 4);
            lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, 6);
            lv_obj_set_style_bg_color(bar, lv_color_hex(0x2A2E3D), LV_PART_MAIN);
            lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
            lv_obj_set_style_bg_color(bar, lv_color_hex(0xEF4444), LV_PART_INDICATOR);
            lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
            lv_obj_set_style_radius(bar, 2, LV_PART_MAIN);
            lv_obj_set_style_radius(bar, 2, LV_PART_INDICATOR);
            lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
        }
    }

    // Fila de modo USB de sistema (id 9): mismo estilo de tarjeta
    {
        lv_obj_t* card = lv_button_create(m_container);
        lv_obj_set_width(card, lv_pct(100));
        lv_obj_set_height(card, 60);
        DefaultTheme::applyButton(card, 14);
        lv_obj_set_user_data(card, (void*)(intptr_t)9);
        lv_obj_add_event_cb(card, btn_event_cb, LV_EVENT_CLICKED, NULL);

        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_left(card, 16, 0);
        lv_obj_set_style_pad_right(card, 16, 0);
        lv_obj_set_style_pad_top(card, 8, 0);
        lv_obj_set_style_pad_bottom(card, 8, 0);

        lv_obj_t* textCont = lv_obj_create(card);
        lv_obj_set_flex_grow(textCont, 1);
        lv_obj_set_style_bg_opa(textCont, 0, 0);
        lv_obj_set_style_border_width(textCont, 0, 0);
        lv_obj_set_flex_flow(textCont, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(textCont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_all(textCont, 0, 0);
        lv_obj_set_style_pad_row(textCont, 2, 0);
        lv_obj_remove_flag(textCont, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* titleLbl = lv_label_create(textCont);
        lv_label_set_text(titleLbl, tr(StrId::STR_CFG_USB_MODE));
        lv_obj_set_style_text_color(titleLbl, DefaultTheme::getTextColor(), 0);
        lv_obj_set_style_text_font(titleLbl, &lv_font_montserrat_16, 0);

        lv_obj_t* subLbl = lv_label_create(textCont);
        lv_label_set_text(subLbl, usbSub);
        lv_obj_set_style_text_color(subLbl, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_font(subLbl, &lv_font_montserrat_12, 0);

        lv_obj_t* iconRight = lv_label_create(card);
        lv_label_set_text(iconRight, LV_SYMBOL_REFRESH);
        lv_obj_set_style_text_color(iconRight, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_font(iconRight, &lv_font_montserrat_14, 0);
    }

    // Fila de idioma ES/EN (id 10): mismo estilo de tarjeta
    {
        lv_obj_t* card = lv_button_create(m_container);
        lv_obj_set_width(card, lv_pct(100));
        lv_obj_set_height(card, 60);
        DefaultTheme::applyButton(card, 14);
        lv_obj_set_user_data(card, (void*)(intptr_t)10);
        lv_obj_add_event_cb(card, btn_event_cb, LV_EVENT_CLICKED, NULL);

        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_left(card, 16, 0);
        lv_obj_set_style_pad_right(card, 16, 0);
        lv_obj_set_style_pad_top(card, 8, 0);
        lv_obj_set_style_pad_bottom(card, 8, 0);

        lv_obj_t* textCont = lv_obj_create(card);
        lv_obj_set_flex_grow(textCont, 1);
        lv_obj_set_style_bg_opa(textCont, 0, 0);
        lv_obj_set_style_border_width(textCont, 0, 0);
        lv_obj_set_flex_flow(textCont, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(textCont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_all(textCont, 0, 0);
        lv_obj_set_style_pad_row(textCont, 2, 0);
        lv_obj_remove_flag(textCont, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* titleLbl = lv_label_create(textCont);
        lv_label_set_text(titleLbl, tr(StrId::STR_CFG_LANGUAGE));
        lv_obj_set_style_text_color(titleLbl, DefaultTheme::getTextColor(), 0);
        lv_obj_set_style_text_font(titleLbl, &lv_font_montserrat_16, 0);

        lv_obj_t* subLbl = lv_label_create(textCont);
        lv_label_set_text(subLbl, langSub);
        lv_obj_set_style_text_color(subLbl, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_font(subLbl, &lv_font_montserrat_12, 0);

        lv_obj_t* iconRight = lv_label_create(card);
        lv_label_set_text(iconRight, LV_SYMBOL_REFRESH);
        lv_obj_set_style_text_color(iconRight, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_font(iconRight, &lv_font_montserrat_14, 0);
    }

    // Fila de Barra del Sistema (id 12): Auto / TopBar / SideBar Fija / SideBar Ocultable
    {
        const auto curPolicy = UIManager::getInstance().getHeaderLayoutPolicy();
        lv_obj_t* card = lv_button_create(m_container);
        lv_obj_set_width(card, lv_pct(100));
        lv_obj_set_height(card, 60);
        DefaultTheme::applyButton(card, 14);
        lv_obj_set_user_data(card, (void*)(intptr_t)12);
        lv_obj_add_event_cb(card, btn_event_cb, LV_EVENT_CLICKED, NULL);

        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_left(card, 16, 0);
        lv_obj_set_style_pad_right(card, 16, 0);
        lv_obj_set_style_pad_top(card, 8, 0);
        lv_obj_set_style_pad_bottom(card, 8, 0);

        lv_obj_t* textCont = lv_obj_create(card);
        lv_obj_set_flex_grow(textCont, 1);
        lv_obj_set_style_bg_opa(textCont, 0, 0);
        lv_obj_set_style_border_width(textCont, 0, 0);
        lv_obj_set_flex_flow(textCont, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(textCont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_all(textCont, 0, 0);
        lv_obj_set_style_pad_row(textCont, 2, 0);
        lv_obj_remove_flag(textCont, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* titleLbl = lv_label_create(textCont);
        lv_label_set_text(titleLbl, isEnglish ? "System Bar" : "Barra del Sistema");
        lv_obj_set_style_text_color(titleLbl, DefaultTheme::getTextColor(), 0);
        lv_obj_set_style_text_font(titleLbl, &lv_font_montserrat_16, 0);

        lv_obj_t* subLbl = lv_label_create(textCont);
        lv_label_set_text(subLbl, headerLayoutPolicyLabel(curPolicy, isEnglish));
        lv_obj_set_style_text_color(subLbl, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_font(subLbl, &lv_font_montserrat_12, 0);
        s_headerLayoutSubLabel = subLbl;

        lv_obj_t* iconRight = lv_label_create(card);
        lv_label_set_text(iconRight, LV_SYMBOL_LIST);
        lv_obj_set_style_text_color(iconRight, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_font(iconRight, &lv_font_montserrat_14, 0);
    }

    return true;
}

} // namespace ui
} // namespace cbdos
