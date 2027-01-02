#include "QuickSettingsPanel.hpp"
#include "../UiMetrics.hpp"
#include "../themes/DefaultTheme.h"
#include "../UIManager.hpp"
#include "../AppRegistry.hpp"
#include "cbdos/display.hpp"
#include "cbdos/audio.hpp"
#include "cbdos/network.hpp"
#include "cbdos/system.hpp"
#include "cbdos/radio.hpp"
#include "cbdos/mesh/mesh_engine.hpp"
#include "cbdos/config_manager.hpp"
#include "cbdos/notifications.hpp"
#include "cbdos/security.hpp"
#include "cbdos/language.hpp"
#include "cbdos/ble.hpp"
#include "cbdos/screen_capture.hpp"
#include "cbdos/ble_transmitter.hpp"
#include "BleShieldService.hpp"
#include <algorithm>
#include <cstdio>
#include <memory>

namespace cbdos {
namespace ui {

lv_obj_t* QuickSettingsPanel::panelObj = nullptr;
lv_obj_t* QuickSettingsPanel::s_prevFocused = nullptr;
lv_obj_t* QuickSettingsPanel::s_notifSection = nullptr;
lv_obj_t* QuickSettingsPanel::s_btnScreenRec = nullptr;
lv_obj_t* QuickSettingsPanel::s_lblScreenRec = nullptr;
std::vector<lv_obj_t*> QuickSettingsPanel::s_groupControls;

void QuickSettingsPanel::registerControl(lv_obj_t* obj) {
    if (!obj || !lv_obj_is_valid(obj)) return;
    lv_obj_add_event_cb(obj, key_esc_cb, LV_EVENT_KEY, nullptr);
    lv_group_t* grp = lv_group_get_default();
    if (grp) {
        lv_group_add_obj(grp, obj);
    }
    s_groupControls.push_back(obj);
}

void QuickSettingsPanel::key_esc_cb(lv_event_t* e) {
    if (lv_event_get_key(e) == LV_KEY_ESC) {
        hide();
    }
}

void QuickSettingsPanel::hide() {
    if (panelObj && lv_obj_is_valid(panelObj)) {
        // Remover controles y restaurar foco síncronamente ANTES de lv_obj_delete_async
        lv_group_t* grp = lv_group_get_default();
        if (grp) {
            for (lv_obj_t* obj : s_groupControls) {
                if (obj && lv_obj_is_valid(obj)) {
                    lv_group_remove_obj(obj);
                }
            }
            if (s_prevFocused && lv_obj_is_valid(s_prevFocused)) {
                lv_group_focus_obj(s_prevFocused);
            }
        }
        s_groupControls.clear();
        s_prevFocused = nullptr;
        s_notifSection = nullptr;
        s_btnScreenRec = nullptr;
        s_lblScreenRec = nullptr;

        lv_obj_delete_async(panelObj);
        panelObj = nullptr;
    } else {
        s_groupControls.clear();
        s_prevFocused = nullptr;
        s_notifSection = nullptr;
        s_btnScreenRec = nullptr;
        s_lblScreenRec = nullptr;
        panelObj = nullptr;
    }
}

void QuickSettingsPanel::mask_click_cb(lv_event_t* e) {
    hide();
}

void QuickSettingsPanel::volume_slider_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t* slider = (lv_obj_t*)lv_event_get_target(e);
    int32_t val = lv_slider_get_value(slider);
    cbdos::audio::setVolume((uint8_t)val);
    if (code == LV_EVENT_RELEASED) {
        ConfigManager::getInstance().setVolume((uint8_t)val);
    }
}

void QuickSettingsPanel::brightness_slider_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t* slider = (lv_obj_t*)lv_event_get_target(e);
    int32_t val = lv_slider_get_value(slider);
    cbdos::display::setBrightness((uint8_t)val);
    if (code == LV_EVENT_RELEASED) {
        ConfigManager::getInstance().setBrightness((uint8_t)val);
    }
}

void QuickSettingsPanel::wifi_switch_cb(lv_event_t* e) {
    lv_obj_t* sw = (lv_obj_t*)lv_event_get_target(e);
    if (sw) {
        bool checked = lv_obj_has_state(sw, LV_STATE_CHECKED);
        ConfigManager::getInstance().setWifiAutoConnect(checked);
        if (checked) {
            WiFiConfig wifiCfg;
            if (ConfigManager::getInstance().loadWiFi(wifiCfg) && wifiCfg.ssid.length() > 0) {
                if (wifiCfg.useStaticIp) {
                    cbdos::network::connectWifiStatic(
                        wifiCfg.ssid.c_str(),
                        wifiCfg.password.c_str(),
                        wifiCfg.staticIp.c_str(),
                        wifiCfg.gateway.c_str(),
                        wifiCfg.subnet.length() > 0 ? wifiCfg.subnet.c_str() : "255.255.255.0",
                        wifiCfg.dns1.c_str()
                    );
                } else {
                    cbdos::network::connectWifi(wifiCfg.ssid.c_str(), wifiCfg.password.c_str());
                }
            } else {
                cbdos::network::init();
            }
        } else {
            cbdos::network::disconnectWifi();
        }
    }
}

void QuickSettingsPanel::capture_fab_switch_cb(lv_event_t* e) {
    lv_obj_t* sw = (lv_obj_t*)lv_event_get_target(e);
    if (!sw) return;
    // Ya estamos en el hilo LVGL con el lock tomado: se aplica directo a la UI.
    bool checked = lv_obj_has_state(sw, LV_STATE_CHECKED);
    if (checked && !cbdos::capture::hasEncoder()) {
        UIManager::showToast("Captura no disponible en esta placa");
        lv_obj_remove_state(sw, LV_STATE_CHECKED);
        return;
    }
    cbdos::capture::setFloatingButtonEnabledFromUi(checked);
}

void QuickSettingsPanel::refreshCaptureState() {
    if (!panelObj || !lv_obj_is_valid(panelObj) || !s_btnScreenRec || !lv_obj_is_valid(s_btnScreenRec)) {
        return;
    }
    if (cbdos::capture::isRecording()) {
        lv_obj_set_style_bg_color(s_btnScreenRec, lv_color_hex(0xDC2626), 0);
        if (s_lblScreenRec && lv_obj_is_valid(s_lblScreenRec)) {
            lv_label_set_text(s_lblScreenRec, LV_SYMBOL_STOP " Detener grabacion");
        }
    } else {
        lv_obj_set_style_bg_color(s_btnScreenRec, lv_color_hex(0x334155), 0);
        if (s_lblScreenRec && lv_obj_is_valid(s_lblScreenRec)) {
            lv_label_set_text(s_lblScreenRec, LV_SYMBOL_VIDEO " Grabar pantalla");
        }
    }
}

void QuickSettingsPanel::screen_rec_btn_cb(lv_event_t* e) {
    (void)e;
    if (!cbdos::capture::hasEncoder()) {
        UIManager::showToast("Grabacion no disponible en esta placa");
        return;
    }
    if (cbdos::capture::isRecording()) {
        cbdos::capture::stopRecording();
        refreshCaptureState();
    } else {
        QuickSettingsPanel::hide();
        if (!cbdos::capture::startRecording()) {
            UIManager::showToast("No se pudo iniciar grabacion");
        }
    }
}

void QuickSettingsPanel::ble_switch_cb(lv_event_t* e) {
    lv_obj_t* sw = (lv_obj_t*)lv_event_get_target(e);
    if (!sw) return;

    bool checked = lv_obj_has_state(sw, LV_STATE_CHECKED);
    auto* adapter = cbdos::ble::getAdapter();
    if (!adapter || !adapter->isAvailable()) {
        UIManager::showToast("Hardware BLE no disponible");
        lv_obj_remove_state(sw, LV_STATE_CHECKED);
        return;
    }

    if (checked) {
        if (adapter->init("CBDos")) {
            UIManager::showToast("Bluetooth activado");
        } else {
            UIManager::showToast("Error al inicializar BLE");
            lv_obj_remove_state(sw, LV_STATE_CHECKED);
        }
    } else {
        cbdos::ble::BleTransmitter::getInstance().shutdown();
        cbdos::security::BleShieldService::getInstance().shutdownAndReleaseMemory();
        adapter->shutdown();
        UIManager::showToast("Bluetooth apagado");
    }
    UIManager::getInstance().getHeaderBar().update();
}

void QuickSettingsPanel::radio_mode_dropdown_cb(lv_event_t* e) {
    lv_obj_t* dd = (lv_obj_t*)lv_event_get_target(e);
    if (!dd) return;

    uint32_t sel = lv_dropdown_get_selected(dd);
    cbdos::radio::RadioMode mode = cbdos::radio::RadioMode::EspNow;
    switch (sel) {
        case 0: mode = cbdos::radio::RadioMode::WifiSta; break;
        case 1: mode = cbdos::radio::RadioMode::EspNow; break;
        case 2: mode = cbdos::radio::RadioMode::EspNowLR; break;
        case 3: mode = cbdos::radio::RadioMode::Hybrid; break;
        default: break;
    }
    cbdos::radio::setMode(mode);

    char toast[64];
    snprintf(toast, sizeof(toast), "Radio: %s", cbdos::radio::getModeName(mode));
    UIManager::showToast(toast);
}

static lv_obj_t* createSliderRow(lv_obj_t* parent, const char* labelText,
                                  int32_t minVal, int32_t maxVal, int32_t curVal,
                                  lv_event_cb_t cb) {
    lv_obj_t* row = lv_obj_create(parent);
    lv_obj_set_width(row, lv_pct(100));
    lv_obj_set_height(row, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, 0, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_pad_row(row, 4, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_COLUMN);
    DefaultTheme::disableScroll(row);

    lv_obj_t* lbl = lv_label_create(row);
    lv_label_set_text(lbl, labelText);
    lv_obj_set_style_text_color(lbl, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);

    lv_obj_t* slider = lv_slider_create(row);
    lv_obj_set_width(slider, lv_pct(100));
    lv_obj_set_height(slider, 12);
    lv_slider_set_range(slider, minVal, maxVal);
    lv_slider_set_value(slider, curVal, LV_ANIM_OFF);

    lv_obj_set_style_bg_color(slider, lv_color_hex(0x334155), 0);
    lv_obj_set_style_bg_color(slider, DefaultTheme::getPrimaryAccent(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, DefaultTheme::getPrimaryAccent(), LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, 4, LV_PART_KNOB);

    lv_obj_add_event_cb(slider, cb, LV_EVENT_ALL, NULL);
    return slider;
}

void QuickSettingsPanel::toggle() {
    static uint32_t lastToggleMs = 0;
    uint32_t now = lv_tick_get();
    if (now - lastToggleMs < 300) return;
    lastToggleMs = now;

    if (panelObj && lv_obj_is_valid(panelObj)) {
        hide();
        return;
    }

    lv_group_t* grp = lv_group_get_default();
    s_prevFocused = grp ? lv_group_get_focused(grp) : nullptr;
    s_groupControls.clear();

    const auto metrics = UiMetrics::current();
    auto& uiMgr = UIManager::getInstance();
    const auto hdrLayout = uiMgr.getResolvedHeaderLayout();
    const int32_t reservedW = uiMgr.getHeaderBar().getReservedWidth();
    if (hdrLayout == HeaderLayoutResolved::SideBarOverlay) {
        uiMgr.getHeaderBar().closeOverlay();
    }

    panelObj = lv_obj_create(lv_layer_top());
    lv_obj_set_width(panelObj, lv_pct(metrics.isCompact() ? 90 : 65));
    lv_obj_set_style_max_width(panelObj, std::max<int32_t>(220, metrics.maxModalWidth(420) - reservedW), 0);
    lv_obj_set_height(panelObj, LV_SIZE_CONTENT);
    lv_obj_set_style_max_height(panelObj, metrics.maxModalHeight(560), 0);
    lv_obj_add_flag(panelObj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(panelObj, LV_DIR_VER);
    DefaultTheme::applyRaisedCard(panelObj, 18);
    int32_t topY = (hdrLayout == HeaderLayoutResolved::TopBar) ? 56 : 16;
    lv_obj_align(panelObj, LV_ALIGN_TOP_MID, reservedW / 2, topY);
    lv_obj_set_flex_flow(panelObj, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(panelObj, 14, 0);
    lv_obj_set_style_pad_row(panelObj, 10, 0);

    // Fila 0: Header con título y botón X
    lv_obj_t* headerRow = lv_obj_create(panelObj);
    lv_obj_set_width(headerRow, lv_pct(100));
    lv_obj_set_height(headerRow, 30);
    lv_obj_set_style_bg_opa(headerRow, 0, 0);
    lv_obj_set_style_border_width(headerRow, 0, 0);
    lv_obj_set_style_pad_all(headerRow, 0, 0);
    DefaultTheme::disableScroll(headerRow);

    lv_obj_t* lblTitle = lv_label_create(headerRow);
    lv_label_set_text(lblTitle, LV_SYMBOL_SETTINGS " Ajustes Rápidos");
    lv_obj_set_style_text_color(lblTitle, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_14, 0);
    lv_obj_align(lblTitle, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t* btnClose = lv_button_create(headerRow);
    lv_obj_set_size(btnClose, 30, 30);
    lv_obj_align(btnClose, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(btnClose, lv_color_hex(0xEF4444), 0);
    lv_obj_set_style_bg_opa(btnClose, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btnClose, 8, 0);
    lv_obj_set_style_shadow_width(btnClose, 0, 0);
    lv_obj_set_style_border_width(btnClose, 0, 0);
    lv_obj_add_event_cb(btnClose, mask_click_cb, LV_EVENT_CLICKED, NULL);
    registerControl(btnClose);

    lv_obj_t* lblX = lv_label_create(btnClose);
    lv_label_set_text(lblX, LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_color(lblX, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(lblX, &lv_font_montserrat_14, 0);
    lv_obj_center(lblX);

    // Fila 1: WiFi Switch
    lv_obj_t* rowWifi = lv_obj_create(panelObj);
    lv_obj_set_width(rowWifi, lv_pct(100));
    lv_obj_set_height(rowWifi, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(rowWifi, 0, 0);
    lv_obj_set_style_border_width(rowWifi, 0, 0);
    lv_obj_set_style_pad_all(rowWifi, 0, 0);
    lv_obj_set_flex_flow(rowWifi, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(rowWifi, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(rowWifi);

    lv_obj_t* lblWifi = lv_label_create(rowWifi);
    lv_label_set_text(lblWifi, LV_SYMBOL_WIFI " Conexión WiFi");
    lv_obj_set_style_text_color(lblWifi, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(lblWifi, &lv_font_montserrat_12, 0);

    lv_obj_t* swWifi = lv_switch_create(rowWifi);
    if (cbdos::network::isConnected() || ConfigManager::getInstance().isWifiAutoConnect()) {
        lv_obj_add_state(swWifi, LV_STATE_CHECKED);
    }
    lv_obj_add_event_cb(swWifi, wifi_switch_cb, LV_EVENT_VALUE_CHANGED, NULL);
    registerControl(swWifi);

    // Fila 1b: Bluetooth LE Switch
    lv_obj_t* rowBle = lv_obj_create(panelObj);
    lv_obj_set_width(rowBle, lv_pct(100));
    lv_obj_set_height(rowBle, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(rowBle, 0, 0);
    lv_obj_set_style_border_width(rowBle, 0, 0);
    lv_obj_set_style_pad_all(rowBle, 0, 0);
    lv_obj_set_flex_flow(rowBle, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(rowBle, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(rowBle);

    lv_obj_t* lblBle = lv_label_create(rowBle);
    lv_label_set_text(lblBle, LV_SYMBOL_BLUETOOTH " Bluetooth LE");
    lv_obj_set_style_text_color(lblBle, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(lblBle, &lv_font_montserrat_12, 0);

    lv_obj_t* swBle = lv_switch_create(rowBle);
    auto bleState = cbdos::ble::getState();
    if (bleState != cbdos::ble::BleAdapterState::Off && bleState != cbdos::ble::BleAdapterState::Unavailable) {
        lv_obj_add_state(swBle, LV_STATE_CHECKED);
    }
    if (bleState == cbdos::ble::BleAdapterState::Unavailable) {
        lv_obj_add_state(swBle, LV_STATE_DISABLED);
    }
    lv_obj_add_event_cb(swBle, ble_switch_cb, LV_EVENT_VALUE_CHANGED, NULL);
    registerControl(swBle);

    // Fila 1c: Botón flotante de captura de pantalla
    lv_obj_t* rowCap = lv_obj_create(panelObj);
    lv_obj_set_width(rowCap, lv_pct(100));
    lv_obj_set_height(rowCap, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(rowCap, 0, 0);
    lv_obj_set_style_border_width(rowCap, 0, 0);
    lv_obj_set_style_pad_all(rowCap, 0, 0);
    lv_obj_set_flex_flow(rowCap, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(rowCap, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(rowCap);

    lv_obj_t* lblCap = lv_label_create(rowCap);
    lv_label_set_text(lblCap, LV_SYMBOL_IMAGE " Boton de captura");
    lv_obj_set_style_text_color(lblCap, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(lblCap, &lv_font_montserrat_12, 0);

    lv_obj_t* swCap = lv_switch_create(rowCap);
    if (cbdos::capture::isFloatingButtonEnabled()) lv_obj_add_state(swCap, LV_STATE_CHECKED);
    if (!cbdos::capture::hasEncoder()) lv_obj_add_state(swCap, LV_STATE_DISABLED);
    lv_obj_add_event_cb(swCap, capture_fab_switch_cb, LV_EVENT_VALUE_CHANGED, NULL);
    registerControl(swCap);

    // Fila 1d: Botón Grabar / Detener pantalla
    s_btnScreenRec = lv_button_create(panelObj);
    lv_obj_set_width(s_btnScreenRec, lv_pct(100));
    lv_obj_set_height(s_btnScreenRec, 32);
    DefaultTheme::applyButton(s_btnScreenRec, 8);
    if (!cbdos::capture::hasEncoder()) {
        lv_obj_add_state(s_btnScreenRec, LV_STATE_DISABLED);
    }
    lv_obj_add_event_cb(s_btnScreenRec, screen_rec_btn_cb, LV_EVENT_CLICKED, NULL);
    registerControl(s_btnScreenRec);

    s_lblScreenRec = lv_label_create(s_btnScreenRec);
    lv_obj_set_style_text_font(s_lblScreenRec, &lv_font_montserrat_12, 0);
    lv_obj_center(s_lblScreenRec);
    refreshCaptureState();

    // Fila 2: Slider Volumen
    lv_obj_t* sliderVol = createSliderRow(panelObj, LV_SYMBOL_AUDIO " Volumen",
                    0, 100, cbdos::audio::getVolume(),
                    volume_slider_cb);
    registerControl(sliderVol);

    // Fila 3: Slider Brillo
    lv_obj_t* sliderBright = createSliderRow(panelObj, LV_SYMBOL_EYE_OPEN " Brillo",
                    10, 100, cbdos::display::getBrightness(),
                    brightness_slider_cb);
    registerControl(sliderBright);

    // Fila 4: Selector Modo de Radio
    lv_obj_t* rowRadio = lv_obj_create(panelObj);
    lv_obj_set_width(rowRadio, lv_pct(100));
    lv_obj_set_height(rowRadio, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(rowRadio, 0, 0);
    lv_obj_set_style_border_width(rowRadio, 0, 0);
    lv_obj_set_style_pad_all(rowRadio, 0, 0);
    lv_obj_set_style_pad_row(rowRadio, 4, 0);
    lv_obj_set_flex_flow(rowRadio, LV_FLEX_FLOW_COLUMN);
    DefaultTheme::disableScroll(rowRadio);

    lv_obj_t* lblRadio = lv_label_create(rowRadio);
    lv_label_set_text(lblRadio, LV_SYMBOL_SETTINGS " Modo Radio Integrada");
    lv_obj_set_style_text_color(lblRadio, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(lblRadio, &lv_font_montserrat_12, 0);

    lv_obj_t* ddRadio = lv_dropdown_create(rowRadio);
    lv_obj_set_width(ddRadio, lv_pct(100));
    lv_obj_set_height(ddRadio, 34);
    lv_dropdown_set_options(ddRadio,
        "Wi-Fi (Estación TCP/IP)\n"
        "ESP-NOW Normal (1-2 Mbps)\n"
        "ESP-NOW Long Range\n"
        "Híbrido (Wi-Fi + ESP-NOW)"
    );
    uint16_t currentModeIdx = 1;
    auto curMode = cbdos::radio::getMode();
    if (curMode == cbdos::radio::RadioMode::WifiSta) currentModeIdx = 0;
    else if (curMode == cbdos::radio::RadioMode::EspNow) currentModeIdx = 1;
    else if (curMode == cbdos::radio::RadioMode::EspNowLR) currentModeIdx = 2;
    else if (curMode == cbdos::radio::RadioMode::Hybrid) currentModeIdx = 3;

    lv_dropdown_set_selected(ddRadio, currentModeIdx);
    lv_obj_set_style_radius(ddRadio, 8, 0);
    lv_obj_set_style_bg_color(ddRadio, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_text_color(ddRadio, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(ddRadio, &lv_font_montserrat_12, 0);
    lv_obj_set_style_border_color(ddRadio, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_add_event_cb(ddRadio, radio_mode_dropdown_cb, LV_EVENT_VALUE_CHANGED, NULL);
    registerControl(ddRadio);

    // Botón directo a Configuración de Radio
    lv_obj_t* btnOpenRadio = lv_button_create(panelObj);
    lv_obj_set_width(btnOpenRadio, lv_pct(100));
    lv_obj_set_height(btnOpenRadio, 32);
    DefaultTheme::applyButton(btnOpenRadio, 8);
    lv_obj_set_style_bg_color(btnOpenRadio, lv_color_hex(0x0284C7), 0);
    lv_obj_add_event_cb(btnOpenRadio, [](lv_event_t* e) {
        (void)e;
        QuickSettingsPanel::hide();
        AppRegistry::getInstance().open("config", "radio");
    }, LV_EVENT_CLICKED, NULL);
    registerControl(btnOpenRadio);

    lv_obj_t* lblBtnOpen = lv_label_create(btnOpenRadio);
    lv_label_set_text(lblBtnOpen, "Configuración de Radio Integrada");
    lv_obj_set_style_text_font(lblBtnOpen, &lv_font_montserrat_12, 0);
    lv_obj_center(lblBtnOpen);

    // Divisor y sección de Notificaciones
    lv_obj_t* sep = lv_obj_create(panelObj);
    lv_obj_set_width(sep, lv_pct(100));
    lv_obj_set_height(sep, 1);
    lv_obj_set_style_bg_color(sep, lv_color_hex(0x334155), 0);
    lv_obj_set_style_bg_opa(sep, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(sep, 0, 0);
    lv_obj_set_style_pad_all(sep, 0, 0);

    s_notifSection = lv_obj_create(panelObj);
    lv_obj_set_width(s_notifSection, lv_pct(100));
    lv_obj_set_height(s_notifSection, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(s_notifSection, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_notifSection, 0, 0);
    lv_obj_set_style_pad_all(s_notifSection, 0, 0);
    lv_obj_set_style_pad_row(s_notifSection, 6, 0);
    lv_obj_set_flex_flow(s_notifSection, LV_FLEX_FLOW_COLUMN);
    DefaultTheme::disableScroll(s_notifSection);

    cbdos::notifications::NotificationCenter::getInstance().markAllRead();
    UIManager::getInstance().getHeaderBar().updateNotificationBadge();
    refreshNotifications();

    if (grp) {
        lv_group_focus_obj(btnClose);
    }
}

void QuickSettingsPanel::refreshNotifications() {
    if (!panelObj || !lv_obj_is_valid(panelObj) || !s_notifSection || !lv_obj_is_valid(s_notifSection)) {
        return;
    }

    // Remover del lv_group cualquier botón previo dentro de s_notifSection
    lv_group_t* grp = lv_group_get_default();
    auto removeDescendant = [grp](lv_obj_t* obj) {
        if (!obj || !lv_obj_is_valid(obj)) return false;
        lv_obj_t* p = lv_obj_get_parent(obj);
        while (p) {
            if (p == s_notifSection) {
                if (grp) lv_group_remove_obj(obj);
                return true;
            }
            p = lv_obj_get_parent(p);
        }
        return false;
    };
    s_groupControls.erase(
        std::remove_if(s_groupControls.begin(), s_groupControls.end(), removeDescendant),
        s_groupControls.end());

    lv_obj_clean(s_notifSection);

    auto& nc = cbdos::notifications::NotificationCenter::getInstance();
    auto items = nc.getSnapshot();

    // Cabecera de notificaciones + botón "Limpiar todo"
    lv_obj_t* hdr = lv_obj_create(s_notifSection);
    lv_obj_set_width(hdr, lv_pct(100));
    lv_obj_set_height(hdr, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(hdr, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(hdr, 0, 0);
    lv_obj_set_style_pad_all(hdr, 0, 0);
    lv_obj_set_flex_flow(hdr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(hdr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(hdr);

    char hdrText[48];
    snprintf(hdrText, sizeof(hdrText), LV_SYMBOL_BELL " Notificaciones (%u)",
             static_cast<unsigned>(items.size()));
    lv_obj_t* lblHdr = lv_label_create(hdr);
    lv_label_set_text(lblHdr, hdrText);
    lv_obj_set_style_text_color(lblHdr, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(lblHdr, &lv_font_montserrat_12, 0);

    if (!items.empty()) {
        lv_obj_t* btnClear = lv_button_create(hdr);
        lv_obj_set_height(btnClear, 24);
        lv_obj_set_style_bg_color(btnClear, lv_color_hex(0x334155), 0);
        lv_obj_set_style_radius(btnClear, 6, 0);
        lv_obj_set_style_border_width(btnClear, 0, 0);
        lv_obj_set_style_shadow_width(btnClear, 0, 0);
        lv_obj_set_style_pad_hor(btnClear, 8, 0);
        lv_obj_add_event_cb(btnClear, [](lv_event_t* e) {
            (void)e;
            cbdos::notifications::NotificationCenter::getInstance().clearAll();
            UIManager::getInstance().getHeaderBar().updateNotificationBadge();
            QuickSettingsPanel::refreshNotifications();
        }, LV_EVENT_CLICKED, nullptr);
        registerControl(btnClear);

        lv_obj_t* lblClear = lv_label_create(btnClear);
        lv_label_set_text(lblClear, "Limpiar todo");
        lv_obj_set_style_text_color(lblClear, lv_color_hex(0xE2E8F0), 0);
        lv_obj_set_style_text_font(lblClear, &lv_font_montserrat_12, 0);
        lv_obj_center(lblClear);
    }

    if (items.empty()) {
        lv_obj_t* lblEmpty = lv_label_create(s_notifSection);
        lv_label_set_text(lblEmpty, "Sin notificaciones");
        lv_obj_set_style_text_color(lblEmpty, lv_color_hex(0x64748B), 0);
        lv_obj_set_style_text_font(lblEmpty, &lv_font_montserrat_12, 0);
        return;
    }

    for (const auto& item : items) {
        lv_color_t borderCol = lv_color_hex(0x334155);
        switch (item.priority) {
            case cbdos::notifications::Priority::Critical:
                borderCol = lv_color_hex(0xEF4444);
                break;
            case cbdos::notifications::Priority::High:
                borderCol = lv_color_hex(0xF59E0B);
                break;
            case cbdos::notifications::Priority::Normal:
                borderCol = DefaultTheme::getPrimaryAccent();
                break;
            case cbdos::notifications::Priority::Low:
            default:
                borderCol = lv_color_hex(0x475569);
                break;
        }

        lv_obj_t* card = lv_button_create(s_notifSection);
        lv_obj_set_width(card, lv_pct(100));
        lv_obj_set_height(card, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_color(card, lv_color_hex(0x1E293B), 0);
        lv_obj_set_style_border_color(card, borderCol, 0);
        lv_obj_set_style_border_width(card, 1, 0);
        lv_obj_set_style_border_side(card, LV_BORDER_SIDE_LEFT, 0);
        lv_obj_set_style_radius(card, 8, 0);
        lv_obj_set_style_pad_all(card, 8, 0);
        lv_obj_set_style_pad_row(card, 2, 0);
        lv_obj_set_style_shadow_width(card, 0, 0);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

        lv_obj_t* lblTitle = lv_label_create(card);
        lv_obj_set_width(lblTitle, lv_pct(100));
        lv_label_set_long_mode(lblTitle, LV_LABEL_LONG_WRAP);
        lv_label_set_text(lblTitle, item.title.empty() ? "Aviso" : item.title.c_str());
        lv_obj_set_style_text_color(lblTitle, lv_color_hex(0xF8FAFC), 0);
        lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_12, 0);

        if (!item.body.empty()) {
            lv_obj_t* lblBody = lv_label_create(card);
            lv_obj_set_width(lblBody, lv_pct(100));
            lv_label_set_long_mode(lblBody, LV_LABEL_LONG_WRAP);
            lv_label_set_text(lblBody, item.body.c_str());
            lv_obj_set_style_text_color(lblBody, lv_color_hex(0x94A3B8), 0);
            lv_obj_set_style_text_font(lblBody, &lv_font_montserrat_12, 0);
        }

        struct NotifClickCtx {
            std::string id;
            std::function<void()> onClick;
        };
        auto* ctx = new NotifClickCtx{item.id, item.onClick};
        lv_obj_add_event_cb(card, [](lv_event_t* e) {
            auto* c = static_cast<NotifClickCtx*>(lv_event_get_user_data(e));
            if (!c) return;
            auto cb = c->onClick;
            std::string nid = c->id;
            cbdos::notifications::NotificationCenter::getInstance().dismiss(nid);
            UIManager::getInstance().getHeaderBar().updateNotificationBadge();
            if (cb) {
                QuickSettingsPanel::hide();
                cb();
            } else {
                QuickSettingsPanel::refreshNotifications();
            }
        }, LV_EVENT_CLICKED, ctx);
        lv_obj_add_event_cb(card, [](lv_event_t* e) {
            delete static_cast<NotifClickCtx*>(lv_event_get_user_data(e));
        }, LV_EVENT_DELETE, ctx);

        registerControl(card);
    }
}

} // namespace ui
} // namespace cbdos
