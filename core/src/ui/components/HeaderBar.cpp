#include "HeaderBar.hpp"
#include "ThemeEngine.hpp"
#include "../UiMetrics.hpp"
#include "../themes/DefaultTheme.h"
#include "cbdos/system.hpp"
#include "cbdos/display.hpp"
#include "cbdos/network.hpp"
#include "cbdos/time.hpp"
#include "cbdos/input.hpp"
#include "cbdos/ble.hpp"
#include "cbdos/ble_transmitter.hpp"
#include "../../security/BleShieldService.hpp"
#include "cbdos_build_profile.h"
#include "../views/BaseView.hpp"
#include <cstdio>
#include <cstring>
#include <ctime>

namespace cbdos {
namespace ui {

HeaderBar::HeaderBar()
    : m_parentScreen(nullptr),
      m_container(nullptr),
      m_leftBox(nullptr),
      m_centerBox(nullptr),
      m_rightBox(nullptr),
      m_railMarker(nullptr),
      m_overlayBackdrop(nullptr),
      m_edgeHandle(nullptr),
      m_edgePill(nullptr),
      m_labelTitle(nullptr),
      m_btnHome(nullptr),
      m_btnBack(nullptr),
      m_lblBack(nullptr),
      m_labelClock(nullptr),
      m_labelEthernet(nullptr),
      m_labelWifi(nullptr),
      m_labelBluetooth(nullptr),
      m_labelKeyboard(nullptr),
      m_btnRightAction(nullptr),
      m_labelRightAction(nullptr),
      m_timer(nullptr),
      m_staffPinTimer(nullptr),
      m_backLongPressTimer(nullptr),
      m_overlayAutoHideTimer(nullptr),
      m_backLongPressed(false),
      m_backVisible(false),
      m_homeVisible(false),
      m_barVisible(true),
      m_overlayOpen(false),
      m_edgeHandleAllowed(true),
      m_layout(HeaderLayoutResolved::TopBar),
      m_viewMode(ViewMode::Translucent),
      m_reservedWidth(0),
      m_onClickCb(nullptr),
      m_onHomeCb(nullptr),
      m_onBackCb(nullptr),
      m_onForceCloseCb(nullptr),
      m_onRightActionCb(nullptr),
      m_onStaffPinCb(nullptr),
      m_lastUpdateMs(0) {
}

HeaderBar::~HeaderBar() {
    cancelOverlayAutoHideTimer();
    if (m_timer) {
        lv_timer_delete(m_timer);
        m_timer = nullptr;
    }
    if (m_staffPinTimer) {
        lv_timer_delete(m_staffPinTimer);
        m_staffPinTimer = nullptr;
    }
    if (m_backLongPressTimer) {
        lv_timer_delete(m_backLongPressTimer);
        m_backLongPressTimer = nullptr;
    }
    if (m_edgeHandle && lv_obj_is_valid(m_edgeHandle)) {
        lv_obj_delete(m_edgeHandle);
        m_edgeHandle = nullptr;
    }
    if (m_overlayBackdrop && lv_obj_is_valid(m_overlayBackdrop)) {
        lv_obj_delete(m_overlayBackdrop);
        m_overlayBackdrop = nullptr;
    }
    if (m_container && lv_obj_is_valid(m_container)) {
        lv_obj_delete(m_container);
        m_container = nullptr;
    }
}

bool HeaderBar::init(lv_obj_t* parent) {
    if (!parent) return false;

    m_parentScreen = parent;
    const auto& palette = ThemeEngine::getInstance().getPalette();

    // 0. Backdrop clicable para SideBarOverlay (oculto por defecto)
    m_overlayBackdrop = lv_obj_create(parent);
    lv_obj_remove_flag(m_overlayBackdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(m_overlayBackdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(m_overlayBackdrop, LV_PCT(100), LV_PCT(100));
    lv_obj_align(m_overlayBackdrop, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_bg_color(m_overlayBackdrop, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(m_overlayBackdrop, LV_OPA_30, 0);
    lv_obj_set_style_border_width(m_overlayBackdrop, 0, 0);
    lv_obj_set_style_radius(m_overlayBackdrop, 0, 0);
    lv_obj_set_style_pad_all(m_overlayBackdrop, 0, 0);
    lv_obj_add_event_cb(m_overlayBackdrop, backdropEventHandler, LV_EVENT_CLICKED, this);
    lv_obj_add_flag(m_overlayBackdrop, LV_OBJ_FLAG_HIDDEN);

    // 1. Contenedor HeaderBar
    m_container = lv_obj_create(parent);
    lv_obj_remove_flag(m_container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(m_container, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(m_container, containerGestureEventHandler, LV_EVENT_GESTURE, this);
    lv_obj_add_event_cb(m_container, containerGestureEventHandler, LV_EVENT_PRESSED, this);

#if defined(CONFIG_CBDOS_PROFILE_RED)
    // Barra Plana Táctica en Perfil RED (100% ancho, 38px, Y=0, radio 0)
    lv_obj_set_size(m_container, LV_PCT(100), 38);
    lv_obj_align(m_container, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(m_container, lv_color_hex(0x0A0A0A), 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(m_container, lv_color_hex(0x330005), 0);
    lv_obj_set_style_border_width(m_container, 1, 0);
    lv_obj_set_style_border_side(m_container, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_radius(m_container, 0, 0);
    lv_obj_set_style_pad_hor(m_container, 12, 0);
    lv_obj_set_style_pad_ver(m_container, 0, 0);
#else
    // Estilo Glassmorphism translúcido original (Isla Flotante)
    lv_obj_set_size(m_container, LV_PCT(94), 44);
    lv_obj_align(m_container, LV_ALIGN_TOP_MID, 0, 8);
    lv_obj_set_style_bg_color(m_container, lv_color_hex(0x1B1E29), 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_70, 0);
    lv_obj_set_style_border_color(m_container, lv_color_hex(0x3B4252), 0);
    lv_obj_set_style_border_width(m_container, 1, 0);
    lv_obj_set_style_radius(m_container, 14, 0);
    lv_obj_set_style_pad_hor(m_container, 14, 0);
    lv_obj_set_style_pad_ver(m_container, 0, 0);
#endif
    lv_obj_set_style_shadow_width(m_container, 0, 0);

    // Indicador lateral activo estilo rail limpio (oculto en TopBar)
    m_railMarker = lv_obj_create(m_container);
    lv_obj_add_flag(m_railMarker, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_remove_flag(m_railMarker, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(m_railMarker, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(m_railMarker, 3, 24);
    lv_obj_set_pos(m_railMarker, 0, 14);
    lv_obj_set_style_radius(m_railMarker, 2, 0);
    lv_obj_set_style_border_width(m_railMarker, 0, 0);
    lv_obj_set_style_pad_all(m_railMarker, 0, 0);
    lv_obj_set_style_bg_opa(m_railMarker, LV_OPA_COVER, 0);
#if defined(CONFIG_CBDOS_PROFILE_RED)
    lv_obj_set_style_bg_color(m_railMarker, lv_color_hex(0xEF4444), 0);
#else
    lv_obj_set_style_bg_color(m_railMarker, lv_color_hex(palette.accent), 0);
#endif
    lv_obj_add_flag(m_railMarker, LV_OBJ_FLAG_HIDDEN);

    // Layout Flex horizontal por defecto (TopBar)
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_container, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // 2. Izquierda (TopBar) / Bloque Superior (SideBar): Home, Volver, Título
    m_leftBox = lv_obj_create(m_container);
    lv_obj_remove_flag(m_leftBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(m_leftBox, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_leftBox, 0, 0);
    lv_obj_set_style_pad_all(m_leftBox, 0, 0);
    lv_obj_set_size(m_leftBox, LV_SIZE_CONTENT, LV_PCT(100));
    lv_obj_set_flex_flow(m_leftBox, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_leftBox, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    m_btnHome = lv_button_create(m_leftBox);
    lv_obj_set_size(m_btnHome, 40, 38);
    DefaultTheme::applyButton(m_btnHome, 8);
    lv_obj_set_style_shadow_width(m_btnHome, 0, 0);
    lv_obj_t* lblHome = lv_label_create(m_btnHome);
    lv_label_set_text(lblHome, LV_SYMBOL_HOME);
    lv_obj_set_style_text_color(lblHome, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_set_style_text_font(lblHome, &lv_font_montserrat_16, 0);
    lv_obj_center(lblHome);
    lv_obj_add_event_cb(m_btnHome, homeBtnEventHandler, LV_EVENT_CLICKED, this);
    lv_obj_add_flag(m_btnHome, LV_OBJ_FLAG_HIDDEN);

    m_btnBack = lv_button_create(m_leftBox);
#if defined(CONFIG_CBDOS_PROFILE_RED)
    lv_obj_set_size(m_btnBack, 36, 28);
    DefaultTheme::applyButton(m_btnBack, 6);
    m_lblBack = lv_label_create(m_btnBack);
    lv_label_set_text(m_lblBack, LV_SYMBOL_LEFT);
#else
    lv_obj_set_size(m_btnBack, 84, 30);
    DefaultTheme::applyButton(m_btnBack, 10);
    m_lblBack = lv_label_create(m_btnBack);
    lv_label_set_text(m_lblBack, LV_SYMBOL_LEFT " Volver");
#endif
    lv_obj_set_style_text_color(m_lblBack, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_set_style_text_font(m_lblBack, &lv_font_montserrat_14, 0);
    lv_obj_center(m_lblBack);
    lv_obj_add_event_cb(m_btnBack, backBtnEventHandler, LV_EVENT_ALL, this);
    lv_obj_add_flag(m_btnBack, LV_OBJ_FLAG_HIDDEN);

    m_labelTitle = lv_label_create(m_leftBox);
    lv_label_set_text(m_labelTitle, "CBDos");
    lv_obj_set_style_text_color(m_labelTitle, lv_color_hex(palette.textPrimary), 0);
    lv_obj_set_style_text_font(m_labelTitle, &lv_font_montserrat_14, 0);

    // 3. Centro (TopBar) / Bloque Inferior Reloj (SideBar)
    m_centerBox = lv_obj_create(m_container);
    lv_obj_remove_flag(m_centerBox, LV_OBJ_FLAG_SCROLLABLE);
#if !CBDOS_FEATURE_KIOSK_LOCK
    lv_obj_add_flag(m_centerBox, LV_OBJ_FLAG_CLICKABLE);
#endif
    lv_obj_set_style_bg_opa(m_centerBox, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_centerBox, 0, 0);
    lv_obj_set_style_pad_hor(m_centerBox, 24, 0);
    lv_obj_set_style_pad_ver(m_centerBox, 0, 0);
    lv_obj_set_size(m_centerBox, LV_SIZE_CONTENT, LV_PCT(100));
    lv_obj_set_flex_flow(m_centerBox, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_centerBox, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    m_labelClock = lv_label_create(m_centerBox);
    lv_label_set_text(m_labelClock, "--:--");
    lv_obj_set_style_text_color(m_labelClock, lv_color_hex(palette.textPrimary), 0);
    lv_obj_set_style_text_font(m_labelClock, &lv_font_montserrat_16, 0);

#if !CBDOS_FEATURE_KIOSK_LOCK
    // Evento de click EXCLUSIVO en la zona central / bloque reloj
    lv_obj_add_event_cb(m_centerBox, eventHandler, LV_EVENT_CLICKED, this);
#endif

    // 4. Derecha (TopBar) / Bloque Estado (SideBar)
    m_rightBox = lv_obj_create(m_container);
    lv_obj_remove_flag(m_rightBox, LV_OBJ_FLAG_SCROLLABLE);
#if CBDOS_FEATURE_STAFF_PIN
    lv_obj_add_flag(m_rightBox, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(m_rightBox, staffPinEventHandler, LV_EVENT_ALL, this);
#endif
    lv_obj_set_style_bg_opa(m_rightBox, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_rightBox, 0, 0);
    lv_obj_set_style_pad_all(m_rightBox, 0, 0);
    lv_obj_set_size(m_rightBox, LV_SIZE_CONTENT, LV_PCT(100));
    lv_obj_set_flex_flow(m_rightBox, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_rightBox, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    m_btnRightAction = lv_button_create(m_rightBox);
    lv_obj_set_size(m_btnRightAction, 95, 30);
    DefaultTheme::applyButton(m_btnRightAction, 10);
    lv_obj_add_flag(m_btnRightAction, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(m_btnRightAction, rightActionEventHandler, LV_EVENT_CLICKED, this);

    m_labelRightAction = lv_label_create(m_btnRightAction);
    lv_label_set_text(m_labelRightAction, "");
    lv_obj_set_style_text_font(m_labelRightAction, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_labelRightAction, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_center(m_labelRightAction);

    m_labelKeyboard = lv_label_create(m_rightBox);
    lv_label_set_text(m_labelKeyboard, LV_SYMBOL_KEYBOARD);
    lv_obj_set_style_text_color(m_labelKeyboard, lv_color_hex(0x00F5D4), 0); // Cian Cyberpunk
    lv_obj_set_style_text_font(m_labelKeyboard, &lv_font_montserrat_16, 0);
    lv_obj_set_style_pad_right(m_labelKeyboard, 8, 0);
    lv_obj_add_flag(m_labelKeyboard, LV_OBJ_FLAG_HIDDEN);

    m_labelBluetooth = lv_label_create(m_rightBox);
    lv_label_set_text(m_labelBluetooth, LV_SYMBOL_BLUETOOTH);
    lv_obj_set_style_text_color(m_labelBluetooth, lv_color_hex(0x3B82F6), 0);
    lv_obj_set_style_text_font(m_labelBluetooth, &lv_font_montserrat_16, 0);
    lv_obj_set_style_pad_right(m_labelBluetooth, 8, 0);
    lv_obj_add_flag(m_labelBluetooth, LV_OBJ_FLAG_HIDDEN);

    m_labelEthernet = lv_label_create(m_rightBox);
    lv_label_set_text(m_labelEthernet, "ETH");
    lv_obj_set_style_text_color(m_labelEthernet, lv_color_hex(0x64748B), 0);
    lv_obj_set_style_text_font(m_labelEthernet, &lv_font_montserrat_12, 0);
    lv_obj_set_style_pad_right(m_labelEthernet, 8, 0);
    lv_obj_add_flag(m_labelEthernet, LV_OBJ_FLAG_HIDDEN);

    m_labelWifi = lv_label_create(m_rightBox);
    lv_label_set_text(m_labelWifi, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_color(m_labelWifi, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_text_font(m_labelWifi, &lv_font_montserrat_16, 0);

    // 5. Pestaña táctil de borde izquierdo para SideBarOverlay (oculta por defecto)
    m_edgeHandle = lv_obj_create(parent);
    lv_obj_remove_flag(m_edgeHandle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(m_edgeHandle, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_flag(m_edgeHandle, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(m_edgeHandle, 18, 112);
    lv_obj_align(m_edgeHandle, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_opa(m_edgeHandle, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_edgeHandle, 0, 0);
    lv_obj_set_style_pad_all(m_edgeHandle, 0, 0);
    lv_obj_add_event_cb(m_edgeHandle, edgeHandleEventHandler, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(m_edgeHandle, edgeHandleEventHandler, LV_EVENT_GESTURE, this);

    m_edgePill = lv_obj_create(m_edgeHandle);
    lv_obj_remove_flag(m_edgePill, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(m_edgePill, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(m_edgePill, 4, 52);
    lv_obj_align(m_edgePill, LV_ALIGN_LEFT_MID, 2, 0);
    lv_obj_set_style_radius(m_edgePill, 2, 0);
    lv_obj_set_style_border_width(m_edgePill, 0, 0);
    lv_obj_set_style_pad_all(m_edgePill, 0, 0);
#if defined(CONFIG_CBDOS_PROFILE_RED)
    lv_obj_set_style_bg_color(m_edgePill, lv_color_hex(0xEF4444), 0);
#else
    lv_obj_set_style_bg_color(m_edgePill, lv_color_hex(palette.accent), 0);
#endif
    lv_obj_set_style_bg_opa(m_edgePill, LV_OPA_60, 0);
    lv_obj_add_flag(m_edgeHandle, LV_OBJ_FLAG_HIDDEN);

    m_timer = lv_timer_create(timerCallback, 15000, this);
    update();
    return true;
}

void HeaderBar::timerCallback(lv_timer_t* t) {
    auto* self = static_cast<HeaderBar*>(lv_timer_get_user_data(t));
    if (self) {
        self->update();
    }
}

void HeaderBar::setTitle(const char* title) {
    if (m_labelTitle && lv_obj_is_valid(m_labelTitle) && title) {
        lv_label_set_text(m_labelTitle, title);
    }
}

void HeaderBar::showBackButton(bool show, ClickCallback onBack, ClickCallback onForceClose) {
    m_onBackCb = onBack;
    m_onForceCloseCb = onForceClose;
    m_backVisible = show;
    if (m_btnBack && lv_obj_is_valid(m_btnBack)) {
        if (show) {
            lv_obj_remove_flag(m_btnBack, LV_OBJ_FLAG_HIDDEN);
            if (m_labelTitle) lv_obj_add_flag(m_labelTitle, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_btnBack, LV_OBJ_FLAG_HIDDEN);
            if (m_labelTitle) {
                if (isSideBarLayout()) {
                    lv_obj_add_flag(m_labelTitle, LV_OBJ_FLAG_HIDDEN);
                } else {
                    lv_obj_remove_flag(m_labelTitle, LV_OBJ_FLAG_HIDDEN);
                }
            }
            if (m_backLongPressTimer) {
                lv_timer_delete(m_backLongPressTimer);
                m_backLongPressTimer = nullptr;
            }
            m_backLongPressed = false;
        }
    }
}

void HeaderBar::showHomeButton(bool show) {
    m_homeVisible = show;
    if (m_btnHome && lv_obj_is_valid(m_btnHome)) {
        if (show && isSideBarLayout()) {
            lv_obj_remove_flag(m_btnHome, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_btnHome, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void HeaderBar::showWifi(bool show) {
    if (m_labelWifi && lv_obj_is_valid(m_labelWifi)) {
        if (show) {
            lv_obj_remove_flag(m_labelWifi, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_labelWifi, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void HeaderBar::setRightAction(const char* label, ClickCallback onAction) {
    m_onRightActionCb = onAction;
    if (m_btnRightAction && lv_obj_is_valid(m_btnRightAction) && label) {
        if (m_labelRightAction) lv_label_set_text(m_labelRightAction, label);
        lv_obj_remove_flag(m_btnRightAction, LV_OBJ_FLAG_HIDDEN);
    }
}

void HeaderBar::clearRightAction() {
    m_onRightActionCb = nullptr;
    if (m_btnRightAction && lv_obj_is_valid(m_btnRightAction)) {
        lv_obj_add_flag(m_btnRightAction, LV_OBJ_FLAG_HIDDEN);
    }
}

void HeaderBar::eventHandler(lv_event_t* e) {
    auto* self = static_cast<HeaderBar*>(lv_event_get_user_data(e));
    if (!self) return;
    if (self->m_layout == HeaderLayoutResolved::SideBarOverlay) {
        self->closeOverlay();
    }
    if (self->m_onClickCb) {
        self->m_onClickCb();
    }
}

void HeaderBar::homeBtnEventHandler(lv_event_t* e) {
    auto* self = static_cast<HeaderBar*>(lv_event_get_user_data(e));
    if (!self) return;
    if (self->m_layout == HeaderLayoutResolved::SideBarOverlay) {
        self->closeOverlay();
    }
    if (self->m_onHomeCb) {
        self->m_onHomeCb();
    }
}

void HeaderBar::backBtnEventHandler(lv_event_t* e) {
    auto* self = static_cast<HeaderBar*>(lv_event_get_user_data(e));
    if (!self) return;

    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        if (self->m_layout == HeaderLayoutResolved::SideBarOverlay) {
            self->resetOverlayAutoHideTimer();
        }
        self->m_backLongPressed = false;
        if (self->m_backLongPressTimer) {
            lv_timer_delete(self->m_backLongPressTimer);
            self->m_backLongPressTimer = nullptr;
        }
        self->m_backLongPressTimer = lv_timer_create(backBtnTimerCallback, 1000, self);
        lv_timer_set_repeat_count(self->m_backLongPressTimer, 1);
    } else if (code == LV_EVENT_RELEASED) {
        if (self->m_backLongPressTimer) {
            lv_timer_delete(self->m_backLongPressTimer);
            self->m_backLongPressTimer = nullptr;
        }
        if (!self->m_backLongPressed) {
            if (self->m_layout == HeaderLayoutResolved::SideBarOverlay) {
                self->closeOverlay();
            }
            if (self->m_onBackCb) {
                self->m_onBackCb();
            }
        }
    } else if (code == LV_EVENT_PRESS_LOST) {
        if (self->m_backLongPressTimer) {
            lv_timer_delete(self->m_backLongPressTimer);
            self->m_backLongPressTimer = nullptr;
        }
        self->m_backLongPressed = false;
    }
}

void HeaderBar::backBtnTimerCallback(lv_timer_t* t) {
    auto* self = static_cast<HeaderBar*>(lv_timer_get_user_data(t));
    if (!self) return;

    self->m_backLongPressTimer = nullptr;
    self->m_backLongPressed = true;
    if (self->m_layout == HeaderLayoutResolved::SideBarOverlay) {
        self->closeOverlay();
    }
    if (self->m_onForceCloseCb) {
        self->m_onForceCloseCb();
    } else if (self->m_onBackCb) {
        self->m_onBackCb();
    }
}

void HeaderBar::rightActionEventHandler(lv_event_t* e) {
    auto* self = static_cast<HeaderBar*>(lv_event_get_user_data(e));
    if (!self) return;
    if (self->m_layout == HeaderLayoutResolved::SideBarOverlay) {
        self->closeOverlay();
    }
    if (self->m_onRightActionCb) {
        self->m_onRightActionCb();
    }
}

void HeaderBar::setOnClickCallback(ClickCallback cb) {
    m_onClickCb = cb;
}

void HeaderBar::setOnHomeCallback(ClickCallback cb) {
    m_onHomeCb = cb;
}

void HeaderBar::setOnStaffPinRequestCallback(ClickCallback cb) {
    m_onStaffPinCb = cb;
}

void HeaderBar::staffPinEventHandler(lv_event_t* e) {
    auto* self = static_cast<HeaderBar*>(lv_event_get_user_data(e));
    if (!self) return;

    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        if (self->m_staffPinTimer) {
            lv_timer_delete(self->m_staffPinTimer);
            self->m_staffPinTimer = nullptr;
        }
        self->m_staffPinTimer = lv_timer_create(staffPinTimerCallback, 3000, self);
        lv_timer_set_repeat_count(self->m_staffPinTimer, 1);
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        if (self->m_staffPinTimer) {
            lv_timer_delete(self->m_staffPinTimer);
            self->m_staffPinTimer = nullptr;
        }
    }
}

void HeaderBar::staffPinTimerCallback(lv_timer_t* t) {
    auto* self = static_cast<HeaderBar*>(lv_timer_get_user_data(t));
    if (self) {
        self->m_staffPinTimer = nullptr;
        if (self->m_onStaffPinCb) {
            self->m_onStaffPinCb();
        }
    }
}

void HeaderBar::update() {
    if (!m_container || !lv_obj_is_valid(m_container)) return;

    // Actualización y sincronización automática de tiempo (si NTP está activado)
    cbdos::time::update();

    // 1. Reloj NTP Real (HH:MM) - Actualizado cada 15 segundos
    std::time_t rawtime = cbdos::time::getEpoch();
    std::tm* timeinfo = std::localtime(&rawtime);

    char clockBuf[16];
    if (timeinfo && timeinfo->tm_year > (2020 - 1900)) {
        snprintf(clockBuf, sizeof(clockBuf), "%02d:%02d", timeinfo->tm_hour, timeinfo->tm_min);
    } else {
        snprintf(clockBuf, sizeof(clockBuf), "--:--");
    }

    if (m_labelClock && lv_obj_is_valid(m_labelClock)) {
        const char* currentText = lv_label_get_text(m_labelClock);
        if (!currentText || strcmp(currentText, clockBuf) != 0) {
            lv_label_set_text(m_labelClock, clockBuf);
        }
    }

    // 2. Actualizar Ethernet y WiFi
    if (m_labelEthernet && lv_obj_is_valid(m_labelEthernet)) {
        auto eth = cbdos::network::getEthernetInfo();
        if (eth.supported && eth.enabled) {
            lv_obj_remove_flag(m_labelEthernet, LV_OBJ_FLAG_HIDDEN);
            uint32_t col = 0x64748B;
            if (eth.status == cbdos::network::NetStatus::Connected) {
                col = 0x10B981;
            } else if (eth.linkUp) {
                col = 0xF59E0B;
            }
            lv_obj_set_style_text_color(m_labelEthernet, lv_color_hex(col), 0);
        } else {
            lv_obj_add_flag(m_labelEthernet, LV_OBJ_FLAG_HIDDEN);
        }
    }

    if (m_labelWifi && lv_obj_is_valid(m_labelWifi)) {
        bool connected = cbdos::network::isWifiConnected();
        lv_label_set_text(m_labelWifi, LV_SYMBOL_WIFI);
        lv_obj_set_style_text_color(m_labelWifi, lv_color_hex(connected ? 0x10B981 : 0x64748B), 0);
    }

    // 3. Actualizar Estado y Telemetría de Bluetooth (Ataque Rojo / Defensa Azul)
    updateBluetoothStatus();

    // 4. Actualizar Indicador de Teclado Físico
    updateKeyboardStatus();
}

void HeaderBar::updateBluetoothStatus() {
    if (!m_labelBluetooth || !lv_obj_is_valid(m_labelBluetooth)) return;

    auto bleState = cbdos::ble::getState();
    if (cbdos::ble::BleTransmitter::getInstance().isTransmitting() ||
        bleState == cbdos::ble::BleAdapterState::Advertising) {
        lv_obj_remove_flag(m_labelBluetooth, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_text_color(m_labelBluetooth, lv_color_hex(0xEF4444), 0); // Rojo Táctico (Ataque / Emisión)
    } else if (cbdos::security::BleShieldService::getInstance().isScanning() ||
               bleState == cbdos::ble::BleAdapterState::Scanning) {
        lv_obj_remove_flag(m_labelBluetooth, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_text_color(m_labelBluetooth, lv_color_hex(0x3B82F6), 0); // Azul Táctico (Defensa / Monitoreo)
    } else if (bleState == cbdos::ble::BleAdapterState::Idle) {
        lv_obj_remove_flag(m_labelBluetooth, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_text_color(m_labelBluetooth, lv_color_hex(0x10B981), 0); // Verde (Modo Normal / Standby en RAM)
    } else {
        lv_obj_add_flag(m_labelBluetooth, LV_OBJ_FLAG_HIDDEN); // Off o Unavailable
    }
}

void HeaderBar::updateKeyboardStatus() {
    if (m_labelKeyboard && lv_obj_is_valid(m_labelKeyboard)) {
        bool hasKbd = cbdos::input::hasPhysicalKeyboard();
        if (hasKbd) {
            lv_obj_remove_flag(m_labelKeyboard, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_labelKeyboard, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void HeaderBar::onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) {
    (void)theme;
    if (!m_container || !lv_obj_is_valid(m_container)) return;

    if (m_labelTitle && lv_obj_is_valid(m_labelTitle)) {
        lv_obj_set_style_text_color(m_labelTitle, lv_color_hex(palette.textPrimary), 0);
    }
    if (m_labelClock && lv_obj_is_valid(m_labelClock)) {
        lv_obj_set_style_text_color(m_labelClock, lv_color_hex(palette.textPrimary), 0);
    }
#if !defined(CONFIG_CBDOS_PROFILE_RED)
    if (m_railMarker && lv_obj_is_valid(m_railMarker)) {
        lv_obj_set_style_bg_color(m_railMarker, lv_color_hex(palette.accent), 0);
    }
    if (m_edgePill && lv_obj_is_valid(m_edgePill)) {
        lv_obj_set_style_bg_color(m_edgePill, lv_color_hex(palette.accent), 0);
    }
    if (isSideBarLayout()) {
        lv_obj_set_style_bg_color(m_container, lv_color_hex(palette.panel), 0);
        lv_obj_set_style_border_color(m_container, lv_color_hex(palette.panelBorder), 0);
    }
#endif
}

void HeaderBar::edgeHandleEventHandler(lv_event_t* e) {
    auto* self = static_cast<HeaderBar*>(lv_event_get_user_data(e));
    if (!self) return;

    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        self->openOverlay();
    } else if (code == LV_EVENT_GESTURE) {
        lv_indev_t* indev = lv_indev_active();
        if (indev && lv_indev_get_gesture_dir(indev) == LV_DIR_RIGHT) {
            lv_indev_wait_release(indev);
            self->openOverlay();
        }
    }
}

void HeaderBar::backdropEventHandler(lv_event_t* e) {
    auto* self = static_cast<HeaderBar*>(lv_event_get_user_data(e));
    if (self) {
        self->closeOverlay();
    }
}

void HeaderBar::containerGestureEventHandler(lv_event_t* e) {
    auto* self = static_cast<HeaderBar*>(lv_event_get_user_data(e));
    if (!self || self->m_layout != HeaderLayoutResolved::SideBarOverlay || !self->m_overlayOpen) return;

    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        self->resetOverlayAutoHideTimer();
    } else if (code == LV_EVENT_GESTURE) {
        lv_indev_t* indev = lv_indev_active();
        if (indev && lv_indev_get_gesture_dir(indev) == LV_DIR_LEFT) {
            lv_indev_wait_release(indev);
            self->closeOverlay();
        }
    }
}

void HeaderBar::overlayAutoHideCallback(lv_timer_t* t) {
    auto* self = static_cast<HeaderBar*>(lv_timer_get_user_data(t));
    if (!self) return;
    self->m_overlayAutoHideTimer = nullptr;
    self->closeOverlay();
}

void HeaderBar::resetOverlayAutoHideTimer() {
    cancelOverlayAutoHideTimer();
    if (m_layout == HeaderLayoutResolved::SideBarOverlay && m_overlayOpen) {
        m_overlayAutoHideTimer = lv_timer_create(overlayAutoHideCallback, 4500, this);
        lv_timer_set_repeat_count(m_overlayAutoHideTimer, 1);
    }
}

void HeaderBar::cancelOverlayAutoHideTimer() {
    if (m_overlayAutoHideTimer) {
        lv_timer_delete(m_overlayAutoHideTimer);
        m_overlayAutoHideTimer = nullptr;
    }
}

void HeaderBar::openOverlay() {
    if (m_layout != HeaderLayoutResolved::SideBarOverlay || !m_barVisible) return;
    if (!m_container || !lv_obj_is_valid(m_container)) return;

    m_overlayOpen = true;
    if (m_edgeHandle && lv_obj_is_valid(m_edgeHandle)) {
        lv_obj_add_flag(m_edgeHandle, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_overlayBackdrop && lv_obj_is_valid(m_overlayBackdrop)) {
        lv_obj_remove_flag(m_overlayBackdrop, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_to_index(m_overlayBackdrop, -1);
    }
    lv_obj_remove_flag(m_container, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_to_index(m_container, -1);

    // Actualizar hora y conectividad al instante al desplegar la barra
    update();
    resetOverlayAutoHideTimer();
}

void HeaderBar::closeOverlay() {
    cancelOverlayAutoHideTimer();
    m_overlayOpen = false;

    if (m_overlayBackdrop && lv_obj_is_valid(m_overlayBackdrop)) {
        lv_obj_add_flag(m_overlayBackdrop, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_layout == HeaderLayoutResolved::SideBarOverlay) {
        if (m_container && lv_obj_is_valid(m_container)) {
            lv_obj_add_flag(m_container, LV_OBJ_FLAG_HIDDEN);
        }
        if (m_edgeHandle && lv_obj_is_valid(m_edgeHandle)) {
            if (m_barVisible && m_edgeHandleAllowed) {
                lv_obj_remove_flag(m_edgeHandle, LV_OBJ_FLAG_HIDDEN);
                lv_obj_move_to_index(m_edgeHandle, -1);
            } else {
                lv_obj_add_flag(m_edgeHandle, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

void HeaderBar::setEdgeHandleVisible(bool visible) {
    m_edgeHandleAllowed = visible;
    if (!m_edgeHandle || !lv_obj_is_valid(m_edgeHandle)) return;

    if (m_layout == HeaderLayoutResolved::SideBarOverlay && m_barVisible && m_edgeHandleAllowed && !m_overlayOpen) {
        lv_obj_remove_flag(m_edgeHandle, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_to_index(m_edgeHandle, -1);
    } else {
        lv_obj_add_flag(m_edgeHandle, LV_OBJ_FLAG_HIDDEN);
    }
}

void HeaderBar::bringOverlayControlsToFront() {
    if (m_layout != HeaderLayoutResolved::SideBarOverlay || !m_barVisible) return;

    if (m_overlayOpen) {
        if (m_overlayBackdrop && lv_obj_is_valid(m_overlayBackdrop)) {
            lv_obj_move_to_index(m_overlayBackdrop, -1);
        }
        if (m_container && lv_obj_is_valid(m_container)) {
            lv_obj_move_to_index(m_container, -1);
        }
    } else if (m_edgeHandle && lv_obj_is_valid(m_edgeHandle) && m_edgeHandleAllowed) {
        lv_obj_remove_flag(m_edgeHandle, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_to_index(m_edgeHandle, -1);
    }
}

void HeaderBar::setVisible(bool visible) {
    m_barVisible = visible;
    if (!visible) {
        closeOverlay();
        if (m_container && lv_obj_is_valid(m_container)) {
            lv_obj_add_flag(m_container, LV_OBJ_FLAG_HIDDEN);
        }
        if (m_edgeHandle && lv_obj_is_valid(m_edgeHandle)) {
            lv_obj_add_flag(m_edgeHandle, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }

    if (m_layout == HeaderLayoutResolved::SideBarOverlay) {
        if (!m_overlayOpen && m_container && lv_obj_is_valid(m_container)) {
            lv_obj_add_flag(m_container, LV_OBJ_FLAG_HIDDEN);
        }
        bringOverlayControlsToFront();
    } else {
        if (m_container && lv_obj_is_valid(m_container)) {
            lv_obj_remove_flag(m_container, LV_OBJ_FLAG_HIDDEN);
        }
        if (m_edgeHandle && lv_obj_is_valid(m_edgeHandle)) {
            lv_obj_add_flag(m_edgeHandle, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

int32_t HeaderBar::getReservedWidth() const {
    return (m_layout == HeaderLayoutResolved::SideBarDocked && m_barVisible) ? m_reservedWidth : 0;
}

void HeaderBar::applyRailVisualStyle() {
    if (!m_container || !lv_obj_is_valid(m_container)) return;

    const auto& palette = ThemeEngine::getInstance().getPalette();
    const UiMetrics metrics = UiMetrics::current();
    const bool wide = metrics.isWide();
    const bool overlay = (m_layout == HeaderLayoutResolved::SideBarOverlay);

#if defined(CONFIG_CBDOS_PROFILE_RED)
    int32_t railW = wide ? 56 : 50;
    m_reservedWidth = railW;
    lv_obj_set_size(m_container, railW, LV_PCT(100));
    lv_obj_align(m_container, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_bg_color(m_container, lv_color_hex(0x0A0A0A), 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(m_container, lv_color_hex(0x330005), 0);
    lv_obj_set_style_border_width(m_container, 1, 0);
    lv_obj_set_style_border_side(m_container, LV_BORDER_SIDE_RIGHT, 0);
    lv_obj_set_style_radius(m_container, 0, 0);
#else
    lv_obj_set_style_bg_color(m_container, lv_color_hex(palette.panel), 0);
    lv_obj_set_style_border_color(m_container, lv_color_hex(palette.panelBorder), 0);
    lv_obj_set_style_border_width(m_container, 1, 0);

    if (m_viewMode == ViewMode::Solid) {
        int32_t railW = wide ? 56 : 50;
        m_reservedWidth = railW;
        lv_obj_set_size(m_container, railW, LV_PCT(100));
        lv_obj_align(m_container, LV_ALIGN_TOP_LEFT, 0, 0);
        lv_obj_set_style_radius(m_container, 0, 0);
        lv_obj_set_style_bg_opa(m_container, LV_OPA_COVER, 0);
        lv_obj_set_style_border_side(m_container, LV_BORDER_SIDE_RIGHT, 0);
    } else {
        int32_t railW = wide ? 58 : 52;
        int32_t railH = (metrics.height > 24) ? (metrics.height - 16) : metrics.height;
        m_reservedWidth = railW + 12; // margen X=8 + 4px separación con contenido
        lv_obj_set_size(m_container, railW, railH);
        lv_obj_align(m_container, LV_ALIGN_LEFT_MID, 8, 0);
        lv_obj_set_style_radius(m_container, 14, 0);
        lv_obj_set_style_bg_opa(m_container, overlay ? LV_OPA_90 : LV_OPA_80, 0);
        lv_obj_set_style_border_side(m_container, LV_BORDER_SIDE_FULL, 0);
    }
#endif

    lv_obj_set_style_pad_hor(m_container, 0, 0);
    lv_obj_set_style_pad_ver(m_container, 10, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(m_container, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // Orden vertical: Arriba navegación (leftBox), medio-abajo estado (rightBox), abajo reloj (centerBox)
    if (m_leftBox && lv_obj_is_valid(m_leftBox)) {
        lv_obj_set_size(m_leftBox, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(m_leftBox, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(m_leftBox, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(m_leftBox, 6, 0);
        lv_obj_move_to_index(m_leftBox, 0);
    }
    if (m_rightBox && lv_obj_is_valid(m_rightBox)) {
        lv_obj_set_size(m_rightBox, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(m_rightBox, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(m_rightBox, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(m_rightBox, 6, 0);
        lv_obj_move_to_index(m_rightBox, 1);
    }
    if (m_centerBox && lv_obj_is_valid(m_centerBox)) {
        lv_obj_set_size(m_centerBox, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(m_centerBox, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(m_centerBox, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_hor(m_centerBox, 0, 0);
        lv_obj_set_style_pad_ver(m_centerBox, 6, 0);
        lv_obj_move_to_index(m_centerBox, 2);
    }

    if (m_railMarker && lv_obj_is_valid(m_railMarker)) {
        lv_obj_remove_flag(m_railMarker, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(m_railMarker, 0, 14);
    }
    if (m_labelTitle && lv_obj_is_valid(m_labelTitle)) {
        lv_obj_add_flag(m_labelTitle, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_btnHome && lv_obj_is_valid(m_btnHome)) {
        lv_obj_set_size(m_btnHome, 40, 38);
        if (m_homeVisible) {
            lv_obj_remove_flag(m_btnHome, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_btnHome, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (m_btnBack && lv_obj_is_valid(m_btnBack)) {
        lv_obj_set_size(m_btnBack, 40, 38);
        if (m_lblBack && lv_obj_is_valid(m_lblBack)) {
            lv_label_set_text(m_lblBack, LV_SYMBOL_LEFT);
        }
    }
    if (m_btnRightAction && lv_obj_is_valid(m_btnRightAction)) {
        lv_obj_set_size(m_btnRightAction, 42, 30);
    }
    if (m_labelClock && lv_obj_is_valid(m_labelClock)) {
        lv_obj_set_style_text_font(m_labelClock, &lv_font_montserrat_12, 0);
    }
    if (m_labelKeyboard && lv_obj_is_valid(m_labelKeyboard)) lv_obj_set_style_pad_right(m_labelKeyboard, 0, 0);
    if (m_labelBluetooth && lv_obj_is_valid(m_labelBluetooth)) lv_obj_set_style_pad_right(m_labelBluetooth, 0, 0);
    if (m_labelEthernet && lv_obj_is_valid(m_labelEthernet)) lv_obj_set_style_pad_right(m_labelEthernet, 0, 0);
}

void HeaderBar::setLayoutMode(HeaderLayoutResolved layout, ViewMode mode) {
    if (!m_container || !lv_obj_is_valid(m_container)) return;

    HeaderLayoutResolved prevLayout = m_layout;
    m_layout = layout;
    m_viewMode = mode;

    if (prevLayout == HeaderLayoutResolved::SideBarOverlay && layout != HeaderLayoutResolved::SideBarOverlay) {
        closeOverlay();
    }

    if (isSideBarLayout()) {
        applyRailVisualStyle();
        if (m_layout == HeaderLayoutResolved::SideBarOverlay) {
            m_reservedWidth = 0;
            if (!m_overlayOpen) {
                lv_obj_add_flag(m_container, LV_OBJ_FLAG_HIDDEN);
            }
            if (m_barVisible) {
                bringOverlayControlsToFront();
            }
        } else {
            if (m_edgeHandle && lv_obj_is_valid(m_edgeHandle)) {
                lv_obj_add_flag(m_edgeHandle, LV_OBJ_FLAG_HIDDEN);
            }
            if (m_overlayBackdrop && lv_obj_is_valid(m_overlayBackdrop)) {
                lv_obj_add_flag(m_overlayBackdrop, LV_OBJ_FLAG_HIDDEN);
            }
            if (m_barVisible) {
                lv_obj_remove_flag(m_container, LV_OBJ_FLAG_HIDDEN);
            }
        }
        return;
    }

    // Modo TopBar (comportamiento clásico horizontal)
    m_reservedWidth = 0;
    if (m_edgeHandle && lv_obj_is_valid(m_edgeHandle)) {
        lv_obj_add_flag(m_edgeHandle, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_overlayBackdrop && lv_obj_is_valid(m_overlayBackdrop)) {
        lv_obj_add_flag(m_overlayBackdrop, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_railMarker && lv_obj_is_valid(m_railMarker)) {
        lv_obj_add_flag(m_railMarker, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_btnHome && lv_obj_is_valid(m_btnHome)) {
        lv_obj_add_flag(m_btnHome, LV_OBJ_FLAG_HIDDEN);
    }

    bool landscape = cbdos::display::isLandscape();
    int32_t barHeight = landscape ? 34 : 44;

    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_container, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    if (m_leftBox && lv_obj_is_valid(m_leftBox)) {
        lv_obj_set_size(m_leftBox, LV_SIZE_CONTENT, LV_PCT(100));
        lv_obj_set_flex_flow(m_leftBox, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(m_leftBox, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(m_leftBox, 0, 0);
        lv_obj_move_to_index(m_leftBox, 0);
    }
    if (m_centerBox && lv_obj_is_valid(m_centerBox)) {
        lv_obj_set_size(m_centerBox, LV_SIZE_CONTENT, LV_PCT(100));
        lv_obj_set_flex_flow(m_centerBox, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(m_centerBox, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_hor(m_centerBox, 24, 0);
        lv_obj_set_style_pad_ver(m_centerBox, 0, 0);
        lv_obj_move_to_index(m_centerBox, 1);
    }
    if (m_rightBox && lv_obj_is_valid(m_rightBox)) {
        lv_obj_set_size(m_rightBox, LV_SIZE_CONTENT, LV_PCT(100));
        lv_obj_set_flex_flow(m_rightBox, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(m_rightBox, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(m_rightBox, 0, 0);
        lv_obj_move_to_index(m_rightBox, 2);
    }

    if (m_btnBack && lv_obj_is_valid(m_btnBack)) {
#if defined(CONFIG_CBDOS_PROFILE_RED)
        lv_obj_set_size(m_btnBack, 36, 28);
        if (m_lblBack && lv_obj_is_valid(m_lblBack)) lv_label_set_text(m_lblBack, LV_SYMBOL_LEFT);
#else
        lv_obj_set_size(m_btnBack, 84, 30);
        if (m_lblBack && lv_obj_is_valid(m_lblBack)) lv_label_set_text(m_lblBack, LV_SYMBOL_LEFT " Volver");
#endif
    }
    if (m_labelTitle && lv_obj_is_valid(m_labelTitle)) {
        if (m_backVisible) {
            lv_obj_add_flag(m_labelTitle, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_remove_flag(m_labelTitle, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (m_btnRightAction && lv_obj_is_valid(m_btnRightAction)) {
        lv_obj_set_size(m_btnRightAction, 95, 30);
    }
    if (m_labelClock && lv_obj_is_valid(m_labelClock)) {
        lv_obj_set_style_text_font(m_labelClock, &lv_font_montserrat_16, 0);
    }
    if (m_labelKeyboard && lv_obj_is_valid(m_labelKeyboard)) lv_obj_set_style_pad_right(m_labelKeyboard, 8, 0);
    if (m_labelBluetooth && lv_obj_is_valid(m_labelBluetooth)) lv_obj_set_style_pad_right(m_labelBluetooth, 8, 0);
    if (m_labelEthernet && lv_obj_is_valid(m_labelEthernet)) lv_obj_set_style_pad_right(m_labelEthernet, 8, 0);

#if defined(CONFIG_CBDOS_PROFILE_RED)
    barHeight = landscape ? 32 : 38;
    lv_obj_set_size(m_container, LV_PCT(100), barHeight);
    lv_obj_align(m_container, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(m_container, lv_color_hex(0x0A0A0A), 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(m_container, lv_color_hex(0x330005), 0);
    lv_obj_set_style_border_width(m_container, 1, 0);
    lv_obj_set_style_border_side(m_container, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_radius(m_container, 0, 0);
    lv_obj_set_style_pad_hor(m_container, 12, 0);
    lv_obj_set_style_pad_ver(m_container, 0, 0);
#else
    lv_obj_set_style_bg_color(m_container, lv_color_hex(0x1B1E29), 0);
    lv_obj_set_style_border_color(m_container, lv_color_hex(0x3B4252), 0);
    lv_obj_set_style_border_width(m_container, 1, 0);
    lv_obj_set_style_pad_hor(m_container, 14, 0);
    lv_obj_set_style_pad_ver(m_container, 0, 0);
    if (mode == ViewMode::Solid) {
        lv_obj_set_size(m_container, LV_PCT(100), barHeight);
        lv_obj_align(m_container, LV_ALIGN_TOP_MID, 0, 0);
        lv_obj_set_style_radius(m_container, 0, 0);
        lv_obj_set_style_bg_opa(m_container, LV_OPA_COVER, 0);
        lv_obj_set_style_border_side(m_container, LV_BORDER_SIDE_BOTTOM, 0);
    } else {
        lv_obj_set_size(m_container, LV_PCT(94), barHeight);
        lv_obj_align(m_container, LV_ALIGN_TOP_MID, 0, landscape ? 4 : 8);
        lv_obj_set_style_radius(m_container, landscape ? 8 : 14, 0);
        lv_obj_set_style_bg_opa(m_container, LV_OPA_70, 0);
        lv_obj_set_style_border_side(m_container, LV_BORDER_SIDE_FULL, 0);
    }
#endif

    if (m_barVisible) {
        lv_obj_remove_flag(m_container, LV_OBJ_FLAG_HIDDEN);
    }
}

void HeaderBar::setMode(ViewMode mode) {
    setLayoutMode(m_layout, mode);
}

} // namespace ui
} // namespace cbdos
