#include "HeaderBar.hpp"
#include "ThemeEngine.hpp"
#include "../UiMetrics.hpp"
#include "../assets/SystemIcons.hpp"
#include "../themes/DefaultTheme.h"
#include "cbdos/system.hpp"
#include "cbdos/display.hpp"
#include "cbdos/network.hpp"
#include "cbdos/notifications.hpp"
#include "cbdos/permissions.hpp"
#include "cbdos/language.hpp"
#include "cbdos/screen_capture.hpp"
#include "cbdos/time.hpp"
#include "cbdos/input.hpp"
#include "cbdos/ble.hpp"
#include "cbdos/ble_transmitter.hpp"
#include "BleShieldService.hpp"
#include "cbdos_build_profile.h"
#include "../desktop/BaseView.hpp"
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
      m_railSpacer(nullptr),
      m_railDivider(nullptr),
      m_railDividerBottom(nullptr),
      m_railBottomBox(nullptr),
      m_railMarker(nullptr),
      m_overlayBackdrop(nullptr),
      m_edgeHandle(nullptr),
      m_edgePill(nullptr),
      m_labelTitle(nullptr),
      m_btnBack(nullptr),
      m_lblBack(nullptr),
      m_labelClock(nullptr),
      m_labelEthernet(nullptr),
      m_labelWifi(nullptr),
      m_labelBell(nullptr),
      m_badgeCam(nullptr),
      m_badgeMic(nullptr),
      m_badgeRec(nullptr),
      m_labelBluetooth(nullptr),
      m_labelKeyboard(nullptr),
      m_btnRightAction(nullptr),
      m_labelRightAction(nullptr),
      m_btnTasks(nullptr),
      m_labelTasks(nullptr),
      m_timer(nullptr),
      m_staffPinTimer(nullptr),
      m_backLongPressTimer(nullptr),
      m_overlayAutoHideTimer(nullptr),
      m_backLongPressed(false),
      m_backVisible(false),
      m_barVisible(true),
      m_overlayOpen(false),
      m_edgeHandleAllowed(true),
      m_layout(HeaderLayoutResolved::TopBar),
      m_viewMode(ViewMode::Translucent),
      m_reservedWidth(0),
      m_onClickCb(nullptr),
      m_onBackCb(nullptr),
      m_onForceCloseCb(nullptr),
      m_onRightActionCb(nullptr),
      m_onStaffPinCb(nullptr),
      m_onTasksClickCb(nullptr),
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
    // Estilo translúcido/frosted/sólido conectado a ThemeEngine
    lv_obj_set_size(m_container, LV_PCT(94), 44);
    lv_obj_align(m_container, LV_ALIGN_TOP_MID, 0, 8);
    lv_obj_set_style_bg_color(m_container, lv_color_hex(palette.panel), 0);
    lv_obj_set_style_bg_opa(m_container, ThemeEngine::getInstance().barOpa(false), 0);
    lv_obj_set_style_border_color(m_container, lv_color_hex(palette.panelBorder), 0);
    lv_obj_set_style_border_width(m_container, 1, 0);
    lv_obj_set_style_radius(m_container, 14, 0);
    lv_obj_set_style_pad_hor(m_container, 14, 0);
    lv_obj_set_style_pad_ver(m_container, 0, 0);
#endif
    lv_obj_set_style_shadow_width(m_container, 0, 0);

    // Separador horizontal superior para modo SideBar (oculta en TopBar)
    m_railDivider = lv_obj_create(m_container);
    lv_obj_remove_flag(m_railDivider, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(m_railDivider, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(m_railDivider, LV_PCT(70), 2);
    lv_obj_set_style_radius(m_railDivider, 1, 0);
    lv_obj_set_style_border_width(m_railDivider, 0, 0);
    lv_obj_set_style_pad_all(m_railDivider, 0, 0);
#if defined(CONFIG_CBDOS_PROFILE_RED)
    lv_obj_set_style_bg_color(m_railDivider, lv_color_hex(0x330005), 0);
#else
    lv_obj_set_style_bg_color(m_railDivider, lv_color_hex(palette.panelBorder), 0);
#endif
    lv_obj_set_style_bg_opa(m_railDivider, LV_OPA_70, 0);
    lv_obj_add_flag(m_railDivider, LV_OBJ_FLAG_HIDDEN);

    // Separador horizontal inferior para modo SideBar (oculta en TopBar)
    m_railDividerBottom = lv_obj_create(m_container);
    lv_obj_remove_flag(m_railDividerBottom, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(m_railDividerBottom, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(m_railDividerBottom, LV_PCT(70), 2);
    lv_obj_set_style_radius(m_railDividerBottom, 1, 0);
    lv_obj_set_style_border_width(m_railDividerBottom, 0, 0);
    lv_obj_set_style_pad_all(m_railDividerBottom, 0, 0);
#if defined(CONFIG_CBDOS_PROFILE_RED)
    lv_obj_set_style_bg_color(m_railDividerBottom, lv_color_hex(0x330005), 0);
#else
    lv_obj_set_style_bg_color(m_railDividerBottom, lv_color_hex(palette.panelBorder), 0);
#endif
    lv_obj_set_style_bg_opa(m_railDividerBottom, LV_OPA_70, 0);
    lv_obj_add_flag(m_railDividerBottom, LV_OBJ_FLAG_HIDDEN);

    // Zona inferior fija del Rail: acciones de app arriba + Volver siempre al fondo
    m_railBottomBox = lv_obj_create(m_container);
    lv_obj_remove_flag(m_railBottomBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(m_railBottomBox, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_railBottomBox, 0, 0);
    lv_obj_set_style_pad_all(m_railBottomBox, 0, 0);
    lv_obj_set_size(m_railBottomBox, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(m_railBottomBox, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(m_railBottomBox, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_flag(m_railBottomBox, LV_OBJ_FLAG_HIDDEN);

    // Layout Flex horizontal por defecto (TopBar)
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_container, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // 2. Izquierda (TopBar) / Zona Scrollable de Apps (SideBar)
    m_leftBox = lv_obj_create(m_container);
    lv_obj_remove_flag(m_leftBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(m_leftBox, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_leftBox, 0, 0);
    lv_obj_set_style_pad_all(m_leftBox, 0, 0);
    lv_obj_set_size(m_leftBox, LV_SIZE_CONTENT, LV_PCT(100));
    lv_obj_set_flex_flow(m_leftBox, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_leftBox, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // Indicador lateral activo estilo rail (hijo de m_leftBox para seguir el scroll de apps)
    m_railMarker = lv_obj_create(m_leftBox);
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

    // Espaciador flexible (solo visible en SideBar para agrupar estado + reloj al pie del rail)
    m_railSpacer = lv_obj_create(m_container);
    lv_obj_remove_flag(m_railSpacer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(m_railSpacer, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(m_railSpacer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_railSpacer, 0, 0);
    lv_obj_set_style_pad_all(m_railSpacer, 0, 0);
    lv_obj_set_size(m_railSpacer, 1, 1);
    lv_obj_set_flex_grow(m_railSpacer, 1);
    lv_obj_add_flag(m_railSpacer, LV_OBJ_FLAG_HIDDEN);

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

    // Botón de tareas/apps en ejecución (switcher tipo "dock")
    m_btnTasks = lv_button_create(m_rightBox);
    lv_obj_set_size(m_btnTasks, 40, 28);
    DefaultTheme::applyButton(m_btnTasks, 8);
    lv_obj_add_event_cb(m_btnTasks, tasksBtnEventHandler, LV_EVENT_CLICKED, this);
    lv_obj_add_flag(m_btnTasks, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_to_index(m_btnTasks, 0);

    m_labelTasks = lv_label_create(m_btnTasks);
    lv_label_set_text(m_labelTasks, LV_SYMBOL_LIST " 0");
    lv_obj_set_style_text_font(m_labelTasks, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_labelTasks, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_center(m_labelTasks);

    // El botón de tareas va al extremo izquierdo del bloque derecho
    // (ya creado arriba) - se reordenará al mostrar.
    m_labelBell = lv_label_create(m_rightBox);
    lv_label_set_text(m_labelBell, LV_SYMBOL_BELL);
    lv_obj_set_style_text_color(m_labelBell, lv_color_hex(0xFBBF24), 0);
    lv_obj_set_style_text_font(m_labelBell, &lv_font_montserrat_16, 0);
    lv_obj_set_style_pad_right(m_labelBell, 8, 0);
#if !CBDOS_FEATURE_KIOSK_LOCK
    lv_obj_add_flag(m_labelBell, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(m_labelBell, eventHandler, LV_EVENT_CLICKED, this);
#endif
    lv_obj_add_flag(m_labelBell, LV_OBJ_FLAG_HIDDEN);

    auto createPrivacyBadge = [&](const char* text, uint32_t bgHex, cbdos::permissions::Capability cap) -> lv_obj_t* {
        lv_obj_t* badge = lv_obj_create(m_rightBox);
        lv_obj_remove_flag(badge, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(badge, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(badge, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_color(badge, lv_color_hex(bgHex), 0);
        lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(badge, 0, 0);
        lv_obj_set_style_radius(badge, 6, 0);
        lv_obj_set_style_pad_hor(badge, 6, 0);
        lv_obj_set_style_pad_ver(badge, 2, 0);
        lv_obj_set_style_margin_right(badge, 6, 0);
        lv_obj_set_user_data(badge, reinterpret_cast<void*>(static_cast<uintptr_t>(cap)));
        lv_obj_add_event_cb(badge, privacyBadgeEventHandler, LV_EVENT_CLICKED, this);

        lv_obj_t* lbl = lv_label_create(badge);
        lv_label_set_text(lbl, text);
        lv_obj_set_style_text_color(lbl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
        lv_obj_center(lbl);

        lv_obj_add_flag(badge, LV_OBJ_FLAG_HIDDEN);
        return badge;
    };

    m_badgeCam = createPrivacyBadge("CAM", 0xDC2626, cbdos::permissions::Capability::Camera);
    m_badgeMic = createPrivacyBadge("MIC", 0xEA580C, cbdos::permissions::Capability::Microphone);

    m_badgeRec = lv_obj_create(m_rightBox);
    lv_obj_remove_flag(m_badgeRec, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(m_badgeRec, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(m_badgeRec, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(m_badgeRec, lv_color_hex(0xDC2626), 0);
    lv_obj_set_style_bg_opa(m_badgeRec, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m_badgeRec, 0, 0);
    lv_obj_set_style_radius(m_badgeRec, 6, 0);
    lv_obj_set_style_pad_hor(m_badgeRec, 6, 0);
    lv_obj_set_style_pad_ver(m_badgeRec, 2, 0);
    lv_obj_set_style_margin_right(m_badgeRec, 6, 0);
    lv_obj_add_event_cb(m_badgeRec, recordingBadgeEventHandler, LV_EVENT_CLICKED, this);

    lv_obj_t* lblRec = lv_label_create(m_badgeRec);
    lv_label_set_text(lblRec, "REC");
    lv_obj_set_style_text_color(lblRec, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(lblRec, &lv_font_montserrat_12, 0);
    lv_obj_center(lblRec);

    lv_obj_add_flag(m_badgeRec, LV_OBJ_FLAG_HIDDEN);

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
    updateNotificationBadge();
    updatePrivacyIndicators();
    updateRecordingIndicator();
    update();
    return true;
}

void HeaderBar::updatePrivacyIndicators() {
    auto& pm = cbdos::permissions::PermissionManager::getInstance();
    if (m_badgeCam && lv_obj_is_valid(m_badgeCam)) {
        if (pm.isCapabilityInUse(cbdos::permissions::Capability::Camera)) {
            lv_obj_remove_flag(m_badgeCam, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_badgeCam, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (m_badgeMic && lv_obj_is_valid(m_badgeMic)) {
        if (pm.isCapabilityInUse(cbdos::permissions::Capability::Microphone)) {
            lv_obj_remove_flag(m_badgeMic, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_badgeMic, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void HeaderBar::updateRecordingIndicator() {
    if (m_badgeRec && lv_obj_is_valid(m_badgeRec)) {
        if (cbdos::capture::isRecording()) {
            lv_obj_remove_flag(m_badgeRec, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_badgeRec, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void HeaderBar::recordingBadgeEventHandler(lv_event_t* e) {
    (void)e;
    cbdos::capture::stopRecording();
}

void HeaderBar::privacyBadgeEventHandler(lv_event_t* e) {
    auto* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!target) return;

    auto cap = static_cast<cbdos::permissions::Capability>(
        reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target)));
    cbdos::permissions::PermissionManager::getInstance().revokeActive(cap);

    const bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    cbdos::notifications::NotificationItem item;
    item.id = std::string("priv_cut_") + cbdos::permissions::capabilityKey(cap);
    item.title = isEn ? "Privacy cut" : "Acceso cortado";
    if (cap == cbdos::permissions::Capability::Camera) {
        item.body = isEn ? "Camera access revoked" : "Acceso a camara cortado";
    } else if (cap == cbdos::permissions::Capability::Microphone) {
        item.body = isEn ? "Microphone access revoked" : "Acceso a microfono cortado";
    } else {
        item.body = isEn ? "Access revoked" : "Acceso revocado";
    }
    item.sourceApp = "Permissions";
    item.priority = cbdos::notifications::Priority::High;

    cbdos::notifications::PushOptions opts;
    opts.showToast = true;
    opts.toastDurationMs = 2500;
    cbdos::notifications::NotificationCenter::getInstance().push(item, opts);
}

void HeaderBar::updateNotificationBadge() {
    if (!m_labelBell || !lv_obj_is_valid(m_labelBell)) return;

    auto& nc = cbdos::notifications::NotificationCenter::getInstance();
    size_t count = nc.getCount();
    if (count == 0) {
        lv_obj_add_flag(m_labelBell, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    size_t unread = nc.getUnreadCount();
    lv_obj_set_style_text_color(m_labelBell,
        unread > 0 ? lv_color_hex(0xFBBF24) : lv_color_hex(0x94A3B8), 0);
    lv_obj_remove_flag(m_labelBell, LV_OBJ_FLAG_HIDDEN);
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
    if (isSideBarLayout()) {
        updateRailActiveState();
        updateRailBottomVisibility();
    }
}

void HeaderBar::setRailItems(const std::vector<RailItem>& items) {
    for (auto& slot : m_railSlots) {
        if (slot.btn && lv_obj_is_valid(slot.btn)) {
            lv_obj_delete(slot.btn);
        }
    }
    m_railSlots.clear();
    m_railSlots.reserve(items.size());

    for (const auto& item : items) {
        RailButtonSlot slot;
        slot.id = item.id;
        slot.iconSource = item.iconSource;
        slot.symbol = item.symbol.empty() ? LV_SYMBOL_FILE : item.symbol;
        slot.accentColor = item.accentColor;
        slot.isRunning = item.isRunning;
        slot.longPressTriggered = false;
        slot.onClick = item.onClick;
        slot.onLongPress = item.onLongPress;
        m_railSlots.push_back(std::move(slot));
    }

    rebuildRailButtons();
    if (isSideBarLayout()) {
        applyRailVisualStyle();
    }
}

void HeaderBar::setActiveRailItem(const std::string& id) {
    m_activeRailItemId = id;
    if (isSideBarLayout()) {
        updateRailActiveState();
    }
}

void HeaderBar::rebuildRailButtons() {
    if (!m_leftBox || !lv_obj_is_valid(m_leftBox)) return;

    const auto& palette = ThemeEngine::getInstance().getPalette();
    const UiMetrics metrics = UiMetrics::current();
    const int32_t btnSize = metrics.sidebarButtonSize();
    const int32_t railIconPx = std::max<int32_t>(20, (btnSize * 60) / 100);

    for (size_t i = 0; i < m_railSlots.size(); ++i) {
        auto& slot = m_railSlots[i];
        if (slot.btn && lv_obj_is_valid(slot.btn)) {
            lv_obj_delete(slot.btn);
        }
        slot.lbl = nullptr;
        slot.iconImg = nullptr;
        slot.runDot = nullptr;
        slot.longPressTriggered = false;

        slot.btn = lv_button_create(m_leftBox);
        lv_obj_set_size(slot.btn, btnSize, btnSize);
        lv_obj_set_style_shadow_width(slot.btn, 0, 0);
        lv_obj_set_style_border_width(slot.btn, 0, 0);
        lv_obj_set_user_data(slot.btn, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
        lv_obj_add_event_cb(slot.btn, railItemEventHandler, LV_EVENT_PRESSED, this);
        lv_obj_add_event_cb(slot.btn, railItemEventHandler, LV_EVENT_LONG_PRESSED, this);
        lv_obj_add_event_cb(slot.btn, railItemEventHandler, LV_EVENT_CLICKED, this);

        if (!slot.iconSource.empty()) {
            slot.iconImg = SystemIcons::createIcon(slot.btn, slot.iconSource, railIconPx);
        }
        if (slot.iconImg) {
            lv_obj_center(slot.iconImg);
            lv_obj_remove_flag(slot.iconImg, LV_OBJ_FLAG_CLICKABLE);
        } else {
            slot.lbl = lv_label_create(slot.btn);
            lv_label_set_text(slot.lbl, slot.symbol.c_str());
            lv_obj_set_style_text_color(slot.lbl, lv_color_hex(palette.textSecondary), 0);
            lv_obj_set_style_text_font(slot.lbl, &lv_font_montserrat_16, 0);
            lv_obj_center(slot.lbl);
        }

        if (slot.isRunning) {
            slot.runDot = lv_obj_create(slot.btn);
            lv_obj_add_flag(slot.runDot, LV_OBJ_FLAG_IGNORE_LAYOUT);
            lv_obj_remove_flag(slot.runDot, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_remove_flag(slot.runDot, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_size(slot.runDot, 5, 5);
            lv_obj_set_style_radius(slot.runDot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_border_width(slot.runDot, 0, 0);
            lv_obj_set_style_pad_all(slot.runDot, 0, 0);
#if defined(CONFIG_CBDOS_PROFILE_RED)
            lv_color_t dotCol = (slot.accentColor != 0) ? lv_color_hex(slot.accentColor) : lv_color_hex(0xEF4444);
#else
            lv_color_t dotCol = (slot.accentColor != 0) ? lv_color_hex(slot.accentColor) : lv_color_hex(palette.accent);
#endif
            lv_obj_set_style_bg_color(slot.runDot, dotCol, 0);
            lv_obj_set_style_bg_opa(slot.runDot, LV_OPA_COVER, 0);
            lv_obj_align(slot.runDot, LV_ALIGN_BOTTOM_MID, 0, -2);
        }

        if (!isSideBarLayout()) {
            lv_obj_add_flag(slot.btn, LV_OBJ_FLAG_HIDDEN);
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
    if (isSideBarLayout()) {
        updateRailBottomVisibility();
    }
}

void HeaderBar::clearRightAction() {
    m_onRightActionCb = nullptr;
    if (m_btnRightAction && lv_obj_is_valid(m_btnRightAction)) {
        lv_obj_add_flag(m_btnRightAction, LV_OBJ_FLAG_HIDDEN);
    }
    if (isSideBarLayout()) {
        updateRailBottomVisibility();
    }
}

void HeaderBar::setOnTasksClick(ClickCallback cb) {
    m_onTasksClickCb = cb;
}

void HeaderBar::setRunningAppsCount(int count) {
    if (!m_btnTasks || !lv_obj_is_valid(m_btnTasks)) return;
    // En modo SideBar/Rail las apps abiertas se ven como íconos dinámicos con puntito y se cierran con toque largo
    if (isSideBarLayout() || count <= 0) {
        lv_obj_add_flag(m_btnTasks, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    char buf[24];
    snprintf(buf, sizeof(buf), LV_SYMBOL_LIST " %d", count);
    if (m_labelTasks && lv_obj_is_valid(m_labelTasks)) {
        lv_label_set_text(m_labelTasks, buf);
    }
    // Ajustar ancho según cantidad
    int32_t w = (count >= 10) ? 48 : 40;
    lv_obj_set_width(m_btnTasks, w);
    lv_obj_remove_flag(m_btnTasks, LV_OBJ_FLAG_HIDDEN);
}

void HeaderBar::tasksBtnEventHandler(lv_event_t* e) {
    auto* self = static_cast<HeaderBar*>(lv_event_get_user_data(e));
    if (!self) return;
    if (self->m_layout == HeaderLayoutResolved::SideBarOverlay) {
        self->closeOverlay();
    }
    if (self->m_onTasksClickCb) {
        self->m_onTasksClickCb();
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

void HeaderBar::railItemEventHandler(lv_event_t* e) {
    auto* self = static_cast<HeaderBar*>(lv_event_get_user_data(e));
    auto* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !target) return;

    const lv_event_code_t code = lv_event_get_code(e);
    size_t idx = static_cast<size_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target)));
    if (idx >= self->m_railSlots.size()) return;

    if (code == LV_EVENT_PRESSED) {
        self->m_railSlots[idx].longPressTriggered = false;
        return;
    }

    if (code == LV_EVENT_LONG_PRESSED) {
        self->m_railSlots[idx].longPressTriggered = true;
        if (self->m_railSlots[idx].onLongPress) {
            if (self->m_layout == HeaderLayoutResolved::SideBarOverlay) {
                self->closeOverlay();
            }
            // Copia local: el callback puede reconstruir el rail (destruyendo el slot y su closure)
            ClickCallback cb = self->m_railSlots[idx].onLongPress;
            cb();
        }
        return;
    }

    if (code == LV_EVENT_CLICKED) {
        if (self->m_railSlots[idx].longPressTriggered) {
            self->m_railSlots[idx].longPressTriggered = false;
            return;
        }
        if (self->m_layout == HeaderLayoutResolved::SideBarOverlay) {
            self->closeOverlay();
        }
        if (self->m_railSlots[idx].onClick) {
            // Copia local: el callback puede reconstruir el rail (destruyendo el slot y su closure)
            ClickCallback cb = self->m_railSlots[idx].onClick;
            cb();
        }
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
    if (m_railDivider && lv_obj_is_valid(m_railDivider)) {
        lv_obj_set_style_bg_color(m_railDivider, lv_color_hex(palette.panelBorder), 0);
    }
    if (m_railDividerBottom && lv_obj_is_valid(m_railDividerBottom)) {
        lv_obj_set_style_bg_color(m_railDividerBottom, lv_color_hex(palette.panelBorder), 0);
    }
    setLayoutMode(m_layout, m_viewMode);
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

    // Sincronizar marcador activo, hora y conectividad al desplegar el rail
    updateRailActiveState();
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

void HeaderBar::applyRailButtonStyle(lv_obj_t* btn, int32_t size, int32_t radius, bool active) {
    if (!btn || !lv_obj_is_valid(btn)) return;

    lv_obj_set_size(btn, size, size);
    lv_obj_set_style_radius(btn, radius, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_border_width(btn, 0, LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);

#if defined(CONFIG_CBDOS_PROFILE_RED)
    lv_color_t activeBg = lv_color_hex(0x2B0B10);
    lv_color_t activeBorder = lv_color_hex(0xEF4444);
    lv_color_t pressedBg = lv_color_hex(0x330005);
#else
    auto& te = ThemeEngine::getInstance();
    const auto& palette = te.getPalette();
    lv_color_t activeBg = te.colorButtonPressed();
    lv_color_t activeBorder = lv_color_hex(palette.accent);
    lv_color_t pressedBg = lv_color_hex(palette.primary);
#endif
    lv_obj_set_style_border_width(btn, active ? 1 : 0, 0);
    lv_obj_set_style_border_color(btn, activeBorder, 0);
    lv_obj_set_style_border_opa(btn, active ? LV_OPA_70 : LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(btn, activeBg, 0);
    lv_obj_set_style_bg_opa(btn, active ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(btn, pressedBg, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_40, LV_STATE_PRESSED);
}

void HeaderBar::updateRailActiveState() {
    if (!isSideBarLayout() || !m_container || !lv_obj_is_valid(m_container)) return;

    const UiMetrics metrics = UiMetrics::current();
    const int32_t btnSize = metrics.sidebarButtonSize();
    const int32_t btnRadius = metrics.sidebarButtonRadius();
    const int32_t markerW = metrics.sidebarMarkerWidth();
    const int32_t markerH = metrics.sidebarMarkerHeight();

#if defined(CONFIG_CBDOS_PROFILE_RED)
    lv_color_t activeIconCol = lv_color_hex(0xF8FAFC);
    lv_color_t dimIconCol = lv_color_hex(0x94A3B8);
    lv_color_t accentCol = lv_color_hex(0xEF4444);
#else
    const auto& palette = ThemeEngine::getInstance().getPalette();
    lv_color_t activeIconCol = lv_color_hex(palette.textPrimary);
    lv_color_t dimIconCol = lv_color_hex(palette.textSecondary);
    lv_color_t accentCol = lv_color_hex(palette.accent);
#endif

    lv_obj_t* activeBtn = nullptr;
    bool matchedSlot = false;

    for (auto& slot : m_railSlots) {
        bool isActive = (!m_activeRailItemId.empty() && slot.id == m_activeRailItemId);
        if (isActive) {
            matchedSlot = true;
            activeBtn = slot.btn;
        }
        applyRailButtonStyle(slot.btn, btnSize, btnRadius, isActive);
        if (slot.lbl && lv_obj_is_valid(slot.lbl)) {
            lv_color_t iconCol = isActive
                ? (slot.accentColor != 0 ? lv_color_hex(slot.accentColor) : activeIconCol)
                : dimIconCol;
            lv_obj_set_style_text_color(slot.lbl, iconCol, 0);
        }
    }

    const bool backActive = m_backVisible && !matchedSlot;
    applyRailButtonStyle(m_btnBack, btnSize, btnRadius, backActive);
    if (m_lblBack && lv_obj_is_valid(m_lblBack)) {
        lv_obj_set_style_text_color(m_lblBack, m_backVisible ? accentCol : dimIconCol, 0);
    }

    if (m_railMarker && lv_obj_is_valid(m_railMarker)) {
        if (matchedSlot && activeBtn && lv_obj_is_valid(activeBtn) && !lv_obj_has_flag(activeBtn, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_update_layout(m_container);
            int32_t markerY = lv_obj_get_y(activeBtn) + (btnSize - markerH) / 2;
            lv_obj_set_size(m_railMarker, markerW, markerH);
            lv_obj_set_style_radius(m_railMarker, markerW / 2, 0);
            lv_obj_set_pos(m_railMarker, 0, markerY);
            lv_obj_set_style_bg_color(m_railMarker, accentCol, 0);
            lv_obj_remove_flag(m_railMarker, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_railMarker, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void HeaderBar::updateRailBottomVisibility() {
    if (!isSideBarLayout()) {
        if (m_railDividerBottom && lv_obj_is_valid(m_railDividerBottom)) {
            lv_obj_add_flag(m_railDividerBottom, LV_OBJ_FLAG_HIDDEN);
        }
        if (m_railBottomBox && lv_obj_is_valid(m_railBottomBox)) {
            lv_obj_add_flag(m_railBottomBox, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }

    const bool rightActionVisible =
        (m_btnRightAction && lv_obj_is_valid(m_btnRightAction) &&
         !lv_obj_has_flag(m_btnRightAction, LV_OBJ_FLAG_HIDDEN));
    const bool anyBottom = m_backVisible || rightActionVisible;

    if (m_railDividerBottom && lv_obj_is_valid(m_railDividerBottom)) {
        if (anyBottom) {
            lv_obj_remove_flag(m_railDividerBottom, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_railDividerBottom, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (m_railBottomBox && lv_obj_is_valid(m_railBottomBox)) {
        if (anyBottom) {
            lv_obj_remove_flag(m_railBottomBox, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_railBottomBox, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void HeaderBar::applyRailVisualStyle() {
    if (!m_container || !lv_obj_is_valid(m_container)) return;

    const auto& palette = ThemeEngine::getInstance().getPalette();
    const UiMetrics metrics = UiMetrics::current();
    const bool overlay = (m_layout == HeaderLayoutResolved::SideBarOverlay);

    // Dimensiones 100% proporcionales derivadas de UiMetrics (sin tablas por resolución)
    const int32_t railW = metrics.sidebarWidth();
    const int32_t btnSize = metrics.sidebarButtonSize();
    const int32_t btnRadius = metrics.sidebarButtonRadius();
    const int32_t btnGap = metrics.sidebarButtonGap();
    const int32_t padVer = metrics.sidebarPadVer();
    const lv_font_t* iconFont = (btnSize >= 44) ? &lv_font_montserrat_24 : &lv_font_montserrat_16;

    m_reservedWidth = railW;
    lv_obj_set_size(m_container, railW, LV_PCT(100));
    lv_obj_align(m_container, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_radius(m_container, 0, 0);
    lv_obj_set_style_shadow_width(m_container, 0, 0);

#if defined(CONFIG_CBDOS_PROFILE_RED)
    lv_obj_set_style_bg_color(m_container, lv_color_hex(0x0A0A0A), 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(m_container, lv_color_hex(0x330005), 0);
    lv_obj_set_style_border_width(m_container, 1, 0);
    lv_obj_set_style_border_side(m_container, LV_BORDER_SIDE_RIGHT, 0);
#else
    lv_obj_set_style_bg_color(m_container, lv_color_hex(palette.panel), 0);
    lv_obj_set_style_border_color(m_container, lv_color_hex(palette.panelBorder), 0);
    lv_obj_set_style_border_width(m_container, 1, 0);
    lv_obj_set_style_border_side(m_container, LV_BORDER_SIDE_RIGHT, 0);
    if (m_viewMode == ViewMode::Solid) {
        lv_obj_set_style_bg_opa(m_container, LV_OPA_COVER, 0);
    } else {
        lv_obj_set_style_bg_opa(m_container, ThemeEngine::getInstance().barOpa(overlay), 0);
    }
#endif

    lv_obj_set_style_pad_hor(m_container, 0, 0);
    lv_obj_set_style_pad_ver(m_container, padVer, 0);
    lv_obj_set_style_pad_row(m_container, btnGap, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(m_container, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // Orden vertical: [0] Reloj arriba, [1] Estado, [2] Raya sup, [3] Apps (scrollable), [4] Raya inf, [5] Bottom fijo (Acciones + Volver al fondo)
    if (m_centerBox && lv_obj_is_valid(m_centerBox)) {
        lv_obj_set_size(m_centerBox, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_grow(m_centerBox, 0);
        lv_obj_set_flex_flow(m_centerBox, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(m_centerBox, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_hor(m_centerBox, 0, 0);
        lv_obj_set_style_pad_ver(m_centerBox, 2, 0);
        lv_obj_move_to_index(m_centerBox, 0);
    }
    if (m_rightBox && lv_obj_is_valid(m_rightBox)) {
        lv_obj_set_size(m_rightBox, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_grow(m_rightBox, 0);
        lv_obj_set_flex_flow(m_rightBox, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_flex_align(m_rightBox, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_hor(m_rightBox, 4, 0);
        lv_obj_set_style_pad_column(m_rightBox, 6, 0);
        lv_obj_set_style_pad_row(m_rightBox, 4, 0);
        lv_obj_move_to_index(m_rightBox, 1);
    }
    if (m_railDivider && lv_obj_is_valid(m_railDivider)) {
        lv_obj_set_size(m_railDivider, LV_PCT(70), 2);
#if defined(CONFIG_CBDOS_PROFILE_RED)
        lv_obj_set_style_bg_color(m_railDivider, lv_color_hex(0x330005), 0);
#else
        lv_obj_set_style_bg_color(m_railDivider, lv_color_hex(palette.panelBorder), 0);
#endif
        lv_obj_remove_flag(m_railDivider, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_to_index(m_railDivider, 2);
    }
    if (m_leftBox && lv_obj_is_valid(m_leftBox)) {
        lv_obj_set_size(m_leftBox, LV_PCT(100), 0);
        lv_obj_set_flex_grow(m_leftBox, 1);
        lv_obj_add_flag(m_leftBox, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(m_leftBox, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(m_leftBox, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_flex_flow(m_leftBox, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(m_leftBox, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(m_leftBox, btnGap, 0);
        lv_obj_set_style_pad_ver(m_leftBox, 2, 0);
        lv_obj_move_to_index(m_leftBox, 3);
    }
    if (m_railDividerBottom && lv_obj_is_valid(m_railDividerBottom)) {
        lv_obj_set_size(m_railDividerBottom, LV_PCT(70), 2);
#if defined(CONFIG_CBDOS_PROFILE_RED)
        lv_obj_set_style_bg_color(m_railDividerBottom, lv_color_hex(0x330005), 0);
#else
        lv_obj_set_style_bg_color(m_railDividerBottom, lv_color_hex(palette.panelBorder), 0);
#endif
        lv_obj_move_to_index(m_railDividerBottom, 4);
    }
    if (m_railBottomBox && lv_obj_is_valid(m_railBottomBox)) {
        lv_obj_set_size(m_railBottomBox, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_grow(m_railBottomBox, 0);
        lv_obj_set_flex_flow(m_railBottomBox, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(m_railBottomBox, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(m_railBottomBox, btnGap, 0);
        lv_obj_move_to_index(m_railBottomBox, 5);
        if (m_btnRightAction && lv_obj_is_valid(m_btnRightAction)) {
            if (lv_obj_get_parent(m_btnRightAction) != m_railBottomBox) {
                lv_obj_set_parent(m_btnRightAction, m_railBottomBox);
            }
            lv_obj_move_to_index(m_btnRightAction, 0);
        }
        if (m_btnBack && lv_obj_is_valid(m_btnBack)) {
            if (lv_obj_get_parent(m_btnBack) != m_railBottomBox) {
                lv_obj_set_parent(m_btnBack, m_railBottomBox);
            }
            lv_obj_move_to_index(m_btnBack, 1);
            if (m_lblBack && lv_obj_is_valid(m_lblBack)) {
                lv_label_set_text(m_lblBack, LV_SYMBOL_LEFT);
                lv_obj_set_style_text_font(m_lblBack, iconFont, 0);
            }
        }
    }
    if (m_railSpacer && lv_obj_is_valid(m_railSpacer)) {
        lv_obj_add_flag(m_railSpacer, LV_OBJ_FLAG_HIDDEN);
    }
    updateRailBottomVisibility();

    if (m_labelTitle && lv_obj_is_valid(m_labelTitle)) {
        lv_obj_add_flag(m_labelTitle, LV_OBJ_FLAG_HIDDEN);
    }
    const int32_t railIconPx = std::max<int32_t>(20, (btnSize * 60) / 100);
    for (size_t i = 0; i < m_railSlots.size(); ++i) {
        auto& slot = m_railSlots[i];
        if (slot.btn && lv_obj_is_valid(slot.btn)) {
            lv_obj_move_to_index(slot.btn, static_cast<int32_t>(i));
            lv_obj_remove_flag(slot.btn, LV_OBJ_FLAG_HIDDEN);
            if (slot.iconImg && lv_obj_is_valid(slot.iconImg)) {
                lv_image_set_scale(slot.iconImg, (railIconPx * 256) / 48);
                lv_obj_center(slot.iconImg);
            } else if (slot.lbl && lv_obj_is_valid(slot.lbl)) {
                lv_obj_set_style_text_font(slot.lbl, iconFont, 0);
            }
        }
    }
    if (m_btnRightAction && lv_obj_is_valid(m_btnRightAction)) {
        lv_obj_set_size(m_btnRightAction, btnSize, std::max<int32_t>(28, (btnSize * 65) / 100));
        lv_obj_set_style_radius(m_btnRightAction, btnRadius / 2, 0);
    }
    if (m_btnTasks && lv_obj_is_valid(m_btnTasks)) {
        lv_obj_set_size(m_btnTasks, btnSize, std::max<int32_t>(28, (btnSize * 65) / 100));
        lv_obj_set_style_radius(m_btnTasks, btnRadius / 2, 0);
        if (m_labelTasks && lv_obj_is_valid(m_labelTasks)) {
            lv_obj_set_style_text_font(m_labelTasks, &lv_font_montserrat_12, 0);
        }
    }
    if (m_labelClock && lv_obj_is_valid(m_labelClock)) {
#if defined(LV_FONT_MONTSERRAT_20) && LV_FONT_MONTSERRAT_20
        const lv_font_t* clockFont = (railW >= 76) ? &lv_font_montserrat_20
                                   : (railW >= 62) ? &lv_font_montserrat_16
                                                   : &lv_font_montserrat_14;
#else
        const lv_font_t* clockFont = (railW >= 62) ? &lv_font_montserrat_16
                                                   : &lv_font_montserrat_14;
#endif
        lv_obj_set_style_text_font(m_labelClock, clockFont, 0);
    }
    if (m_labelBell && lv_obj_is_valid(m_labelBell)) lv_obj_set_style_pad_right(m_labelBell, 0, 0);
    if (m_badgeCam && lv_obj_is_valid(m_badgeCam)) lv_obj_set_style_margin_right(m_badgeCam, 0, 0);
    if (m_badgeMic && lv_obj_is_valid(m_badgeMic)) lv_obj_set_style_margin_right(m_badgeMic, 0, 0);
    if (m_badgeRec && lv_obj_is_valid(m_badgeRec)) lv_obj_set_style_margin_right(m_badgeRec, 0, 0);
    if (m_labelKeyboard && lv_obj_is_valid(m_labelKeyboard)) lv_obj_set_style_pad_right(m_labelKeyboard, 0, 0);
    if (m_labelBluetooth && lv_obj_is_valid(m_labelBluetooth)) lv_obj_set_style_pad_right(m_labelBluetooth, 0, 0);
    if (m_labelEthernet && lv_obj_is_valid(m_labelEthernet)) lv_obj_set_style_pad_right(m_labelEthernet, 0, 0);

    updateRailActiveState();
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
    if (m_railDivider && lv_obj_is_valid(m_railDivider)) {
        lv_obj_add_flag(m_railDivider, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_railDividerBottom && lv_obj_is_valid(m_railDividerBottom)) {
        lv_obj_add_flag(m_railDividerBottom, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_railBottomBox && lv_obj_is_valid(m_railBottomBox)) {
        lv_obj_add_flag(m_railBottomBox, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_railMarker && lv_obj_is_valid(m_railMarker)) {
        lv_obj_add_flag(m_railMarker, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_railSpacer && lv_obj_is_valid(m_railSpacer)) {
        lv_obj_add_flag(m_railSpacer, LV_OBJ_FLAG_HIDDEN);
    }
    for (auto& slot : m_railSlots) {
        if (slot.btn && lv_obj_is_valid(slot.btn)) {
            lv_obj_add_flag(slot.btn, LV_OBJ_FLAG_HIDDEN);
        }
    }

    bool landscape = cbdos::display::isLandscape();
    int32_t barHeight = landscape ? 34 : 44;

    lv_obj_set_style_pad_row(m_container, 0, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_container, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    if (m_leftBox && lv_obj_is_valid(m_leftBox)) {
        lv_obj_remove_flag(m_leftBox, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_flex_grow(m_leftBox, 0);
        lv_obj_set_size(m_leftBox, LV_SIZE_CONTENT, LV_PCT(100));
        lv_obj_set_flex_flow(m_leftBox, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(m_leftBox, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(m_leftBox, 0, 0);
        lv_obj_set_style_pad_ver(m_leftBox, 0, 0);
        lv_obj_move_to_index(m_leftBox, 0);
    }
    if (m_btnBack && lv_obj_is_valid(m_btnBack) && m_leftBox && lv_obj_is_valid(m_leftBox)) {
        if (lv_obj_get_parent(m_btnBack) != m_leftBox) {
            lv_obj_set_parent(m_btnBack, m_leftBox);
        }
        lv_obj_move_to_index(m_btnBack, 0);
    }
    if (m_btnRightAction && lv_obj_is_valid(m_btnRightAction) && m_rightBox && lv_obj_is_valid(m_rightBox)) {
        if (lv_obj_get_parent(m_btnRightAction) != m_rightBox) {
            lv_obj_set_parent(m_btnRightAction, m_rightBox);
        }
        lv_obj_move_to_index(m_btnRightAction, 0);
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
        lv_obj_set_style_pad_hor(m_rightBox, 0, 0);
        lv_obj_set_style_pad_column(m_rightBox, 0, 0);
        lv_obj_set_style_pad_row(m_rightBox, 0, 0);
        lv_obj_move_to_index(m_rightBox, 2);
    }

    if (m_btnTasks && lv_obj_is_valid(m_btnTasks)) {
        lv_obj_set_size(m_btnTasks, 40, 28);
        DefaultTheme::applyButton(m_btnTasks, 8);
        if (m_labelTasks && lv_obj_is_valid(m_labelTasks)) {
            lv_obj_set_style_text_font(m_labelTasks, &lv_font_montserrat_12, 0);
        }
    }

    if (m_btnBack && lv_obj_is_valid(m_btnBack)) {
#if defined(CONFIG_CBDOS_PROFILE_RED)
        lv_obj_set_size(m_btnBack, 36, 28);
        DefaultTheme::applyButton(m_btnBack, 6);
        if (m_lblBack && lv_obj_is_valid(m_lblBack)) {
            lv_label_set_text(m_lblBack, LV_SYMBOL_LEFT);
            lv_obj_set_style_text_font(m_lblBack, &lv_font_montserrat_14, 0);
            lv_obj_set_style_text_color(m_lblBack, DefaultTheme::getPrimaryAccent(), 0);
        }
#else
        lv_obj_set_size(m_btnBack, 84, 30);
        DefaultTheme::applyButton(m_btnBack, 10);
        if (m_lblBack && lv_obj_is_valid(m_lblBack)) {
            lv_label_set_text(m_lblBack, LV_SYMBOL_LEFT " Volver");
            lv_obj_set_style_text_font(m_lblBack, &lv_font_montserrat_14, 0);
            lv_obj_set_style_text_color(m_lblBack, DefaultTheme::getPrimaryAccent(), 0);
        }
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
    if (m_labelBell && lv_obj_is_valid(m_labelBell)) lv_obj_set_style_pad_right(m_labelBell, 8, 0);
    if (m_badgeCam && lv_obj_is_valid(m_badgeCam)) lv_obj_set_style_margin_right(m_badgeCam, 6, 0);
    if (m_badgeMic && lv_obj_is_valid(m_badgeMic)) lv_obj_set_style_margin_right(m_badgeMic, 6, 0);
    if (m_badgeRec && lv_obj_is_valid(m_badgeRec)) lv_obj_set_style_margin_right(m_badgeRec, 6, 0);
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
    auto& te = ThemeEngine::getInstance();
    const auto& palette = te.getPalette();
    lv_obj_set_style_bg_color(m_container, lv_color_hex(palette.panel), 0);
    lv_obj_set_style_border_color(m_container, lv_color_hex(palette.panelBorder), 0);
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
        lv_obj_set_style_bg_opa(m_container, te.barOpa(false), 0);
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
