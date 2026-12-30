#include "NetworkManagerView.hpp"
#include "UiMetrics.hpp"
#include "UIManager.hpp"
#include "themes/DefaultTheme.h"
#include "cbdos/network.hpp"
#include "cbdos/time.hpp"
#include "cbdos/system.hpp"
#include "cbdos/ble.hpp"
#include "cbdos/ble_transmitter.hpp"
#include "BleShieldService.hpp"
#include "../lang.hpp"
#include <cstdio>
#include <cstring>
#include <string>
#include <algorithm>

namespace cbdos {
namespace ui {

NetworkManagerView* NetworkManagerView::s_instance = nullptr;
cbdos::radio::RadioConfig NetworkManagerView::s_radioCfg;
WiFiConfig NetworkManagerView::s_wifiCfg;
EthernetConfig NetworkManagerView::s_ethCfg;
static std::vector<cbdos::radio::WifiApInfo> s_scannedAps;
static std::vector<cbdos::radio::DiscoveredNode> s_sweepNodes;

NetworkManagerView::NetworkManagerView()
    : BaseView(cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::CFG_NET)) {
    s_instance = this;
    ConfigManager::getInstance().loadRadio(s_radioCfg);
    ConfigManager::getInstance().loadWiFi(s_wifiCfg);
    ConfigManager::getInstance().loadEthernet(s_ethCfg);
}

NetworkManagerView::~NetworkManagerView() {
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

void NetworkManagerView::onDestroy() {
    UIManager::closeKeyboard();
    BaseView::onDestroy();
}

bool NetworkManagerView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    // Contenedor principal con scroll vertical
    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_container, 8, 0);
    lv_obj_set_style_pad_bottom(m_container, 24, 0);
    lv_obj_set_style_pad_row(m_container, 10, 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_scrollbar_mode(m_container, LV_SCROLLBAR_MODE_AUTO);

    if (cbdos::network::hasEthernet()) {
        buildSlotEthernet(m_container);
    }
    buildSlot0Radio(m_container);
    buildSlotBle(m_container);
    buildSlot1Backpack(m_container);
    buildSlot2Usb(m_container);

    m_lastNetSeq = cbdos::network::getStateSequence();
    updateModeVisibility();

    return true;
}

void NetworkManagerView::onUpdate() {
    uint32_t seq = cbdos::network::getStateSequence();
    if (seq != m_lastNetSeq) {
        m_lastNetSeq = seq;
        refreshEthernetUi();
    }
}

void NetworkManagerView::buildSlotEthernet(lv_obj_t* parent) {
    m_cardEthernet = lv_obj_create(parent);
    lv_obj_set_width(m_cardEthernet, lv_pct(100));
    lv_obj_set_height(m_cardEthernet, LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(m_cardEthernet, 14);
    lv_obj_set_flex_flow(m_cardEthernet, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_cardEthernet, 12, 0);
    lv_obj_set_style_pad_row(m_cardEthernet, 8, 0);

    lv_obj_t* headerRow = lv_obj_create(m_cardEthernet);
    lv_obj_set_size(headerRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(headerRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(headerRow, 0, 0);
    lv_obj_set_style_pad_all(headerRow, 0, 0);
    lv_obj_set_flex_flow(headerRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(headerRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* lblTitle = lv_label_create(headerRow);
    lv_label_set_text(lblTitle, LV_SYMBOL_LOOP " Ethernet RJ45 (10/100 RMII)");
    lv_obj_set_style_text_color(lblTitle, lv_color_white(), 0);
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_14, 0);

    m_swEthPower = lv_switch_create(headerRow);
    auto ethInfo = cbdos::network::getEthernetInfo();
    if (s_ethCfg.enabled || ethInfo.enabled) {
        lv_obj_add_state(m_swEthPower, LV_STATE_CHECKED);
    }
    lv_obj_add_event_cb(m_swEthPower, ethPowerSwCb, LV_EVENT_VALUE_CHANGED, this);

    m_lblEthStatus = lv_label_create(m_cardEthernet);
    lv_obj_set_width(m_lblEthStatus, LV_PCT(100));
    lv_obj_set_style_text_font(m_lblEthStatus, &lv_font_montserrat_12, 0);

    m_boxEthControls = lv_obj_create(m_cardEthernet);
    lv_obj_set_size(m_boxEthControls, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(m_boxEthControls, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_boxEthControls, 0, 0);
    lv_obj_set_style_pad_all(m_boxEthControls, 0, 0);
    lv_obj_set_flex_flow(m_boxEthControls, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_boxEthControls, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    m_ddEthMode = lv_dropdown_create(m_boxEthControls);
    lv_dropdown_set_options(m_ddEthMode, "DHCP Automatico\nIP Estatica");
    lv_dropdown_set_selected(m_ddEthMode, s_ethCfg.useStaticIp ? 1 : 0);
    lv_obj_set_width(m_ddEthMode, LV_PCT(58));
    lv_obj_add_event_cb(m_ddEthMode, ethModeSelectCb, LV_EVENT_VALUE_CHANGED, this);

    m_btnEthConfigIp = lv_button_create(m_boxEthControls);
    lv_obj_set_size(m_btnEthConfigIp, LV_PCT(38), 36);
    lv_obj_set_style_bg_color(m_btnEthConfigIp, lv_color_hex(0x005577), 0);
    lv_obj_set_style_border_color(m_btnEthConfigIp, lv_color_hex(0x00E5FF), 0);
    lv_obj_set_style_border_width(m_btnEthConfigIp, 1, 0);
    lv_obj_add_event_cb(m_btnEthConfigIp, ethConfigIpBtnCb, LV_EVENT_CLICKED, this);
    lv_obj_t* lblBtnIp = lv_label_create(m_btnEthConfigIp);
    lv_label_set_text(lblBtnIp, "Ajustar IP...");
    lv_obj_set_style_text_color(lblBtnIp, lv_color_white(), 0);
    lv_obj_center(lblBtnIp);

    refreshEthernetUi();
}

void NetworkManagerView::refreshEthernetUi() {
    if (!m_cardEthernet || !lv_obj_is_valid(m_cardEthernet)) return;
    auto eth = cbdos::network::getEthernetInfo();

    if (m_swEthPower && lv_obj_is_valid(m_swEthPower)) {
        if (eth.enabled || s_ethCfg.enabled) {
            lv_obj_add_state(m_swEthPower, LV_STATE_CHECKED);
        } else {
            lv_obj_remove_state(m_swEthPower, LV_STATE_CHECKED);
        }
    }

    if (m_lblEthStatus && lv_obj_is_valid(m_lblEthStatus)) {
        if (!eth.enabled) {
            lv_label_set_text(m_lblEthStatus, "Desactivado (Offline)");
            lv_obj_set_style_text_color(m_lblEthStatus, lv_color_hex(0x64748B), 0);
        } else if (!eth.linkUp) {
            lv_label_set_text(m_lblEthStatus, "Activo - Sin cable RJ45 detectado");
            lv_obj_set_style_text_color(m_lblEthStatus, lv_color_hex(0xF59E0B), 0);
        } else if (eth.status != cbdos::network::NetStatus::Connected) {
            lv_label_set_text(m_lblEthStatus, "Enlace 100M activo - Obteniendo IP (DHCP)...");
            lv_obj_set_style_text_color(m_lblEthStatus, lv_color_hex(0x38BDF8), 0);
        } else {
            char buf[192];
            snprintf(buf, sizeof(buf),
                     "Conectado (%s)\nIP: %s  |  Mask: %s\nGW: %s  |  MAC: %s",
                     s_ethCfg.useStaticIp ? "Estatica" : "DHCP",
                     eth.ip.c_str(), eth.subnet.c_str(),
                     eth.gateway.c_str(), eth.mac.c_str());
            lv_label_set_text(m_lblEthStatus, buf);
            lv_obj_set_style_text_color(m_lblEthStatus, lv_color_hex(0x10B981), 0);
        }
    }

    if (m_boxEthControls && lv_obj_is_valid(m_boxEthControls)) {
        if (s_ethCfg.enabled || eth.enabled) {
            lv_obj_remove_flag(m_boxEthControls, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_boxEthControls, LV_OBJ_FLAG_HIDDEN);
        }
    }

    if (m_btnEthConfigIp && lv_obj_is_valid(m_btnEthConfigIp)) {
        if (s_ethCfg.useStaticIp) {
            lv_obj_remove_flag(m_btnEthConfigIp, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_btnEthConfigIp, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void NetworkManagerView::ethPowerSwCb(lv_event_t* e) {
    auto* view = static_cast<NetworkManagerView*>(lv_event_get_user_data(e));
    if (!view || !view->m_swEthPower) return;

    bool checked = lv_obj_has_state(view->m_swEthPower, LV_STATE_CHECKED);
    s_ethCfg.enabled = checked;
    ConfigManager::getInstance().saveEthernet(s_ethCfg);

    if (checked) {
        if (s_ethCfg.useStaticIp && !s_ethCfg.staticIp.empty()) {
            cbdos::network::configureEthernetStatic(
                s_ethCfg.staticIp.c_str(),
                s_ethCfg.gateway.c_str(),
                s_ethCfg.subnet.empty() ? "255.255.255.0" : s_ethCfg.subnet.c_str(),
                s_ethCfg.dns1.c_str()
            );
        } else {
            cbdos::network::configureEthernetDhcp();
        }
    }

    if (!cbdos::network::setEthernetEnabled(checked)) {
        s_ethCfg.enabled = false;
        ConfigManager::getInstance().saveEthernet(s_ethCfg);
        lv_obj_remove_state(view->m_swEthPower, LV_STATE_CHECKED);
        UIManager::showToast("Error inicializando Ethernet");
    } else {
        UIManager::showToast(checked ? "Ethernet RJ45 activado" : "Ethernet RJ45 desactivado");
    }
    view->refreshEthernetUi();
    UIManager::getInstance().getHeaderBar().update();
}

void NetworkManagerView::ethModeSelectCb(lv_event_t* e) {
    auto* view = static_cast<NetworkManagerView*>(lv_event_get_user_data(e));
    if (!view || !view->m_ddEthMode) return;

    uint16_t sel = lv_dropdown_get_selected(view->m_ddEthMode);
    bool wantStatic = (sel == 1);
    s_ethCfg.useStaticIp = wantStatic;
    ConfigManager::getInstance().saveEthernet(s_ethCfg);

    if (!wantStatic) {
        cbdos::network::configureEthernetDhcp();
        UIManager::showToast("Ethernet: DHCP automatico");
    } else if (!s_ethCfg.staticIp.empty()) {
        cbdos::network::configureEthernetStatic(
            s_ethCfg.staticIp.c_str(),
            s_ethCfg.gateway.c_str(),
            s_ethCfg.subnet.empty() ? "255.255.255.0" : s_ethCfg.subnet.c_str(),
            s_ethCfg.dns1.c_str()
        );
        UIManager::showToast("Ethernet: IP estatica aplicada");
    } else {
        view->showEthStaticDialog();
    }
    view->refreshEthernetUi();
}

void NetworkManagerView::ethConfigIpBtnCb(lv_event_t* e) {
    auto* view = static_cast<NetworkManagerView*>(lv_event_get_user_data(e));
    if (view) {
        view->showEthStaticDialog();
    }
}

void NetworkManagerView::showEthStaticDialog() {
    lv_obj_t* modal = lv_obj_create(lv_screen_active());
    lv_obj_set_size(modal, LV_PCT(86), LV_SIZE_CONTENT);
    lv_obj_center(modal);
    lv_obj_set_style_bg_color(modal, lv_color_hex(0x0F172A), 0);
    lv_obj_set_style_border_color(modal, lv_color_hex(0x00E5FF), 0);
    lv_obj_set_style_border_width(modal, 2, 0);
    lv_obj_set_style_radius(modal, 12, 0);
    lv_obj_set_style_pad_all(modal, 12, 0);
    lv_obj_set_flex_flow(modal, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(modal, 8, 0);

    lv_obj_t* lblTitle = lv_label_create(modal);
    lv_label_set_text(lblTitle, "Configurar IP Estatica (Ethernet)");
    lv_obj_set_style_text_color(lblTitle, lv_color_hex(0x00E5FF), 0);
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_14, 0);

    auto makeField = [modal](const char* ph, const std::string& val) {
        lv_obj_t* ta = lv_textarea_create(modal);
        lv_obj_set_size(ta, LV_PCT(100), 36);
        lv_textarea_set_placeholder_text(ta, ph);
        lv_textarea_set_one_line(ta, true);
        if (!val.empty()) {
            lv_textarea_set_text(ta, val.c_str());
        }
        lv_obj_add_event_cb(ta, [](lv_event_t* ev) {
            UIManager::attachKeyboard((lv_obj_t*)lv_event_get_target(ev));
        }, LV_EVENT_FOCUSED, nullptr);
        return ta;
    };

    lv_obj_t* taIp = makeField("IP (ej. 192.168.1.25)",
                               s_ethCfg.staticIp.empty() ? "192.168.1.25" : s_ethCfg.staticIp);
    lv_obj_t* taMask = makeField("Mascara (ej. 255.255.255.0)",
                                 s_ethCfg.subnet.empty() ? "255.255.255.0" : s_ethCfg.subnet);
    lv_obj_t* taGw = makeField("Gateway (ej. 192.168.1.1)",
                               s_ethCfg.gateway.empty() ? "192.168.1.1" : s_ethCfg.gateway);
    lv_obj_t* taDns = makeField("DNS (ej. 8.8.8.8)",
                                s_ethCfg.dns1.empty() ? "8.8.8.8" : s_ethCfg.dns1);

    lv_obj_t* btnRow = lv_obj_create(modal);
    lv_obj_set_size(btnRow, LV_PCT(100), 40);
    lv_obj_set_style_bg_opa(btnRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btnRow, 0, 0);
    lv_obj_set_style_pad_all(btnRow, 0, 0);
    lv_obj_set_flex_flow(btnRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btnRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* btnCancel = lv_button_create(btnRow);
    lv_obj_set_size(btnCancel, LV_PCT(46), 36);
    lv_obj_set_style_bg_color(btnCancel, lv_color_hex(0x334155), 0);
    lv_obj_t* lblC = lv_label_create(btnCancel);
    lv_label_set_text(lblC, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::ST_CANCEL));
    lv_obj_center(lblC);
    lv_obj_add_event_cb(btnCancel, [](lv_event_t* ev) {
        lv_obj_t* m = (lv_obj_t*)lv_event_get_user_data(ev);
        UIManager::closeKeyboard();
        lv_obj_delete(m);
    }, LV_EVENT_CLICKED, modal);

    struct EthStaticCtx {
        NetworkManagerView* view;
        lv_obj_t* modal;
        lv_obj_t* taIp;
        lv_obj_t* taMask;
        lv_obj_t* taGw;
        lv_obj_t* taDns;
    };
    auto* ctx = new EthStaticCtx{this, modal, taIp, taMask, taGw, taDns};

    lv_obj_t* btnSave = lv_button_create(btnRow);
    lv_obj_set_size(btnSave, LV_PCT(48), 36);
    lv_obj_set_style_bg_color(btnSave, lv_color_hex(0x00E5FF), 0);
    lv_obj_t* lblS = lv_label_create(btnSave);
    lv_label_set_text(lblS, "Guardar");
    lv_obj_set_style_text_color(lblS, lv_color_black(), 0);
    lv_obj_center(lblS);
    lv_obj_add_event_cb(btnSave, [](lv_event_t* ev) {
        auto* c = static_cast<EthStaticCtx*>(lv_event_get_user_data(ev));
        if (!c) return;
        const char* ip = lv_textarea_get_text(c->taIp);
        const char* mask = lv_textarea_get_text(c->taMask);
        const char* gw = lv_textarea_get_text(c->taGw);
        const char* dns = lv_textarea_get_text(c->taDns);

        s_ethCfg.useStaticIp = true;
        s_ethCfg.staticIp = ip ? ip : "";
        s_ethCfg.subnet = (mask && mask[0]) ? mask : "255.255.255.0";
        s_ethCfg.gateway = gw ? gw : "";
        s_ethCfg.dns1 = dns ? dns : "";
        ConfigManager::getInstance().saveEthernet(s_ethCfg);

        cbdos::network::configureEthernetStatic(
            s_ethCfg.staticIp.c_str(),
            s_ethCfg.gateway.c_str(),
            s_ethCfg.subnet.c_str(),
            s_ethCfg.dns1.c_str()
        );
        UIManager::showToast("IP estatica guardada");
        UIManager::closeKeyboard();
        lv_obj_delete(c->modal);
        if (s_instance == c->view && c->view) {
            c->view->refreshEthernetUi();
        }
        delete c;
    }, LV_EVENT_CLICKED, ctx);
}

void NetworkManagerView::buildSlotBle(lv_obj_t* parent) {
    m_cardBle = lv_obj_create(parent);
    lv_obj_set_width(m_cardBle, lv_pct(100));
    lv_obj_set_height(m_cardBle, LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(m_cardBle, 14);
    lv_obj_set_flex_flow(m_cardBle, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_cardBle, 12, 0);
    lv_obj_set_style_pad_row(m_cardBle, 8, 0);

    // Cabecera Slot BLE con switch maestro
    lv_obj_t* headerRow = lv_obj_create(m_cardBle);
    lv_obj_set_size(headerRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(headerRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(headerRow, 0, 0);
    lv_obj_set_style_pad_all(headerRow, 0, 0);
    lv_obj_set_flex_flow(headerRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(headerRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* lblTitle = lv_label_create(headerRow);
    lv_label_set_text(lblTitle, LV_SYMBOL_BLUETOOTH " Bluetooth LE");
    lv_obj_set_style_text_color(lblTitle, lv_color_white(), 0);
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_14, 0);

    m_swBlePower = lv_switch_create(headerRow);
    auto bleState = cbdos::ble::getState();
    if (bleState != cbdos::ble::BleAdapterState::Off && bleState != cbdos::ble::BleAdapterState::Unavailable) {
        lv_obj_add_state(m_swBlePower, LV_STATE_CHECKED);
    }
    if (bleState == cbdos::ble::BleAdapterState::Unavailable) {
        lv_obj_add_state(m_swBlePower, LV_STATE_DISABLED);
    }
    lv_obj_add_event_cb(m_swBlePower, blePowerSwCb, LV_EVENT_VALUE_CHANGED, this);

    m_lblBleStatus = lv_label_create(m_cardBle);
    lv_obj_set_style_text_font(m_lblBleStatus, &lv_font_montserrat_12, 0);

    refreshBleUi();
}

void NetworkManagerView::refreshBleUi() {
    if (!m_lblBleStatus || !lv_obj_is_valid(m_lblBleStatus)) return;

    auto bleState = cbdos::ble::getState();
    switch (bleState) {
        case cbdos::ble::BleAdapterState::Unavailable:
            lv_label_set_text(m_lblBleStatus, "No disponible");
            lv_obj_set_style_text_color(m_lblBleStatus, lv_color_hex(0x64748B), 0);
            break;
        case cbdos::ble::BleAdapterState::Off:
            lv_label_set_text(m_lblBleStatus, "Apagado");
            lv_obj_set_style_text_color(m_lblBleStatus, lv_color_hex(0x94A3B8), 0);
            break;
        case cbdos::ble::BleAdapterState::Idle:
            lv_label_set_text(m_lblBleStatus, "En espera");
            lv_obj_set_style_text_color(m_lblBleStatus, lv_color_hex(0x10B981), 0);
            break;
        case cbdos::ble::BleAdapterState::Scanning:
            lv_label_set_text(m_lblBleStatus, "Escaneando");
            lv_obj_set_style_text_color(m_lblBleStatus, lv_color_hex(0x3B82F6), 0);
            break;
        case cbdos::ble::BleAdapterState::Advertising:
            lv_label_set_text(m_lblBleStatus, "Transmitiendo");
            lv_obj_set_style_text_color(m_lblBleStatus, lv_color_hex(0xEF4444), 0);
            break;
    }
}

void NetworkManagerView::blePowerSwCb(lv_event_t* e) {
    auto* view = static_cast<NetworkManagerView*>(lv_event_get_user_data(e));
    if (!view) return;

    bool checked = lv_obj_has_state(view->m_swBlePower, LV_STATE_CHECKED);
    auto* adapter = cbdos::ble::getAdapter();
    if (!adapter || !adapter->isAvailable()) {
        UIManager::showToast("Hardware BLE no disponible");
        lv_obj_remove_state(view->m_swBlePower, LV_STATE_CHECKED);
        return;
    }

    if (checked) {
        if (adapter->init("CBDos")) {
            UIManager::showToast("Bluetooth activado");
        } else {
            UIManager::showToast("Error al inicializar BLE");
            lv_obj_remove_state(view->m_swBlePower, LV_STATE_CHECKED);
        }
    } else {
        cbdos::ble::BleTransmitter::getInstance().shutdown();
        cbdos::security::BleShieldService::getInstance().shutdownAndReleaseMemory();
        adapter->shutdown();
        UIManager::showToast("Bluetooth apagado");
    }
    view->refreshBleUi();
    UIManager::getInstance().getHeaderBar().update();
}

void NetworkManagerView::buildSlot0Radio(lv_obj_t* parent) {
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_width(card, lv_pct(100));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(card, 14);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(card, 12, 0);
    lv_obj_set_style_pad_row(card, 10, 0);

    // Cabecera Slot 0 con switch maestro
    lv_obj_t* headerRow = lv_obj_create(card);
    lv_obj_set_size(headerRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(headerRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(headerRow, 0, 0);
    lv_obj_set_style_pad_all(headerRow, 0, 0);
    lv_obj_set_flex_flow(headerRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(headerRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* lblTitle = lv_label_create(headerRow);
    lv_label_set_text(lblTitle, (std::string(LV_SYMBOL_WIFI " ") + cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_SLOT0)).c_str());
    lv_obj_set_style_text_color(lblTitle, lv_color_white(), 0);
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_14, 0);

    m_swPower = lv_switch_create(headerRow);
    if (s_radioCfg.enabled && s_radioCfg.mode != cbdos::radio::RadioMode::Off) {
        lv_obj_add_state(m_swPower, LV_STATE_CHECKED);
    }
    lv_obj_add_event_cb(m_swPower, radioPowerSwCb, LV_EVENT_VALUE_CHANGED, this);

    // Selector de Modo
    lv_obj_t* rowMode = lv_obj_create(card);
    lv_obj_set_size(rowMode, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(rowMode, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(rowMode, 0, 0);
    lv_obj_set_style_pad_all(rowMode, 0, 0);
    lv_obj_set_flex_flow(rowMode, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(rowMode, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* lblMode = lv_label_create(rowMode);
    lv_label_set_text(lblMode, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_MODE));
    lv_obj_set_style_text_color(lblMode, lv_color_hex(0x94A3B8), 0);

    m_ddMode = lv_dropdown_create(rowMode);
    lv_obj_set_size(m_ddMode, 160, 36);
    lv_dropdown_set_options(m_ddMode, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_MODES));
    
    if (s_radioCfg.mode == cbdos::radio::RadioMode::EspNow) lv_dropdown_set_selected(m_ddMode, 0);
    else if (s_radioCfg.mode == cbdos::radio::RadioMode::EspNowLR) lv_dropdown_set_selected(m_ddMode, 1);
    else if (s_radioCfg.mode == cbdos::radio::RadioMode::WifiSta) lv_dropdown_set_selected(m_ddMode, 2);
    else if (s_radioCfg.mode == cbdos::radio::RadioMode::Off) lv_dropdown_set_selected(m_ddMode, 4);
    else lv_dropdown_set_selected(m_ddMode, 0);

    lv_obj_add_event_cb(m_ddMode, modeSelectCb, LV_EVENT_VALUE_CHANGED, this);

    // ────────────────────────────────────────────────────────────
    // Sub-Panel ESP-NOW / LR (Canal + Potencia + Barrido)
    // ────────────────────────────────────────────────────────────
    m_boxMeshControls = lv_obj_create(card);
    lv_obj_set_size(m_boxMeshControls, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(m_boxMeshControls, lv_color_hex(0x131722), 0);
    lv_obj_set_style_border_color(m_boxMeshControls, lv_color_hex(0x222B3D), 0);
    lv_obj_set_style_border_width(m_boxMeshControls, 1, 0);
    lv_obj_set_style_radius(m_boxMeshControls, 8, 0);
    lv_obj_set_style_pad_all(m_boxMeshControls, 10, 0);
    lv_obj_set_flex_flow(m_boxMeshControls, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_boxMeshControls, 8, 0);

    m_lblChannelVal = lv_label_create(m_boxMeshControls);
    char bufCh[32];
    snprintf(bufCh, sizeof(bufCh), cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_CH), s_radioCfg.channel);
    lv_label_set_text(m_lblChannelVal, bufCh);
    lv_obj_set_style_text_color(m_lblChannelVal, lv_color_hex(0x00E5FF), 0);

    m_sliderChannel = lv_slider_create(m_boxMeshControls);
    lv_obj_set_width(m_sliderChannel, lv_pct(100));
    lv_slider_set_range(m_sliderChannel, 1, 13);
    lv_slider_set_value(m_sliderChannel, s_radioCfg.channel, LV_ANIM_OFF);
    lv_obj_add_event_cb(m_sliderChannel, channelSliderCb, LV_EVENT_VALUE_CHANGED, this);

    m_lblTxVal = lv_label_create(m_boxMeshControls);
    char bufTx[32];
    snprintf(bufTx, sizeof(bufTx), cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_TX), s_radioCfg.txPower);
    lv_label_set_text(m_lblTxVal, bufTx);
    lv_obj_set_style_text_color(m_lblTxVal, lv_color_hex(0x00E5FF), 0);

    m_sliderTx = lv_slider_create(m_boxMeshControls);
    lv_obj_set_width(m_sliderTx, lv_pct(100));
    lv_slider_set_range(m_sliderTx, 2, 20);
    lv_slider_set_value(m_sliderTx, s_radioCfg.txPower, LV_ANIM_OFF);
    lv_obj_add_event_cb(m_sliderTx, txPowerSliderCb, LV_EVENT_VALUE_CHANGED, this);

    // Botón Barrido ESP-NOW
    m_btnSweep = lv_button_create(m_boxMeshControls);
    lv_obj_set_size(m_btnSweep, LV_PCT(100), 36);
    lv_obj_set_style_bg_color(m_btnSweep, lv_color_hex(0x1F293D), 0);
    lv_obj_set_style_border_color(m_btnSweep, lv_color_hex(0x00E5FF), 0);
    lv_obj_set_style_border_width(m_btnSweep, 1, 0);
    lv_obj_add_event_cb(m_btnSweep, sweepBtnCb, LV_EVENT_CLICKED, this);
    lv_obj_t* lblSwp = lv_label_create(m_btnSweep);
    lv_label_set_text(lblSwp, (std::string(LV_SYMBOL_REFRESH " ") + cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_SWEEP)).c_str());
    lv_obj_set_style_text_color(lblSwp, lv_color_hex(0x00E5FF), 0);
    lv_obj_center(lblSwp);

    m_lblSweepStatus = lv_label_create(m_boxMeshControls);
    lv_label_set_text(m_lblSweepStatus, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_SWEEP_IDLE));
    lv_obj_set_style_text_color(m_lblSweepStatus, lv_color_hex(0x64748B), 0);
    lv_obj_set_style_text_font(m_lblSweepStatus, &lv_font_montserrat_12, 0);

    m_sweepListContainer = lv_obj_create(m_boxMeshControls);
    lv_obj_set_size(m_sweepListContainer, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(m_sweepListContainer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_sweepListContainer, 0, 0);
    lv_obj_set_style_pad_all(m_sweepListContainer, 0, 0);
    lv_obj_set_flex_flow(m_sweepListContainer, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_sweepListContainer, 4, 0);

    // ────────────────────────────────────────────────────────────
    // Sub-Panel Wi-Fi STA (Escaneo + Conexión + IP)
    // ────────────────────────────────────────────────────────────
    m_boxWifiControls = lv_obj_create(card);
    lv_obj_set_size(m_boxWifiControls, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(m_boxWifiControls, lv_color_hex(0x131722), 0);
    lv_obj_set_style_border_color(m_boxWifiControls, lv_color_hex(0x222B3D), 0);
    lv_obj_set_style_border_width(m_boxWifiControls, 1, 0);
    lv_obj_set_style_radius(m_boxMeshControls, 8, 0);
    lv_obj_set_style_pad_all(m_boxWifiControls, 10, 0);
    lv_obj_set_flex_flow(m_boxWifiControls, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_boxWifiControls, 8, 0);

    m_btnScanWifi = lv_button_create(m_boxWifiControls);
    lv_obj_set_size(m_btnScanWifi, LV_PCT(100), 36);
    lv_obj_set_style_bg_color(m_btnScanWifi, lv_color_hex(0x005577), 0);
    lv_obj_set_style_border_color(m_btnScanWifi, lv_color_hex(0x00E5FF), 0);
    lv_obj_set_style_border_width(m_btnScanWifi, 1, 0);
    lv_obj_add_event_cb(m_btnScanWifi, wifiScanBtnCb, LV_EVENT_CLICKED, this);
    lv_obj_t* lblScn = lv_label_create(m_btnScanWifi);
    lv_label_set_text(lblScn, (std::string(LV_SYMBOL_WIFI " ") + cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_SCAN)).c_str());
    lv_obj_set_style_text_color(lblScn, lv_color_white(), 0);
    lv_obj_center(lblScn);

    m_lblWifiScanStatus = lv_label_create(m_boxWifiControls);
    lv_label_set_text(m_lblWifiScanStatus, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_SCAN_IDLE));
    lv_obj_set_style_text_color(m_lblWifiScanStatus, lv_color_hex(0x64748B), 0);
    lv_obj_set_style_text_font(m_lblWifiScanStatus, &lv_font_montserrat_12, 0);

    m_wifiListContainer = lv_obj_create(m_boxWifiControls);
    lv_obj_set_size(m_wifiListContainer, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(m_wifiListContainer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_wifiListContainer, 0, 0);
    lv_obj_set_style_pad_all(m_wifiListContainer, 0, 0);
    lv_obj_set_flex_flow(m_wifiListContainer, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_wifiListContainer, 4, 0);
}

void NetworkManagerView::buildSlot1Backpack(lv_obj_t* parent) {
    m_cardBackpack = lv_obj_create(parent);
    lv_obj_set_width(m_cardBackpack, lv_pct(100));
    lv_obj_set_height(m_cardBackpack, LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(m_cardBackpack, 14);
    lv_obj_set_flex_flow(m_cardBackpack, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_cardBackpack, 12, 0);
    lv_obj_set_style_pad_row(m_cardBackpack, 8, 0);

    lv_obj_t* rowHeader = lv_obj_create(m_cardBackpack);
    lv_obj_set_size(rowHeader, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(rowHeader, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(rowHeader, 0, 0);
    lv_obj_set_style_pad_all(rowHeader, 0, 0);
    lv_obj_set_flex_flow(rowHeader, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(rowHeader, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* lblTitle = lv_label_create(rowHeader);
    lv_label_set_text(lblTitle, (std::string(LV_SYMBOL_DRIVE " ") + cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_SLOT1)).c_str());
    lv_obj_set_style_text_color(lblTitle, lv_color_white(), 0);
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_14, 0);

    auto* iface1 = cbdos::network::NetworkInterfaceManager::getInstance().getInterface(1);
    bool isConnected = iface1 && iface1->isReady();

    m_lblBackpackStatus = lv_label_create(m_cardBackpack);
    if (!isConnected) {
        lv_label_set_text(m_lblBackpackStatus, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_BP_OFF));
        lv_obj_set_style_text_color(m_lblBackpackStatus, lv_color_hex(0x64748B), 0);
    } else {
        lv_label_set_text(m_lblBackpackStatus, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_BP_ON));
        lv_obj_set_style_text_color(m_lblBackpackStatus, lv_color_hex(0x10B981), 0);
    }
    lv_obj_set_style_text_font(m_lblBackpackStatus, &lv_font_montserrat_12, 0);
}

void NetworkManagerView::buildSlot2Usb(lv_obj_t* parent) {
    m_cardUsb = lv_obj_create(parent);
    lv_obj_set_width(m_cardUsb, lv_pct(100));
    lv_obj_set_height(m_cardUsb, LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(m_cardUsb, 14);
    lv_obj_set_flex_flow(m_cardUsb, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_cardUsb, 12, 0);
    lv_obj_set_style_pad_row(m_cardUsb, 8, 0);

    lv_obj_t* rowHeader = lv_obj_create(m_cardUsb);
    lv_obj_set_size(rowHeader, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(rowHeader, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(rowHeader, 0, 0);
    lv_obj_set_style_pad_all(rowHeader, 0, 0);
    lv_obj_set_flex_flow(rowHeader, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(rowHeader, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* lblTitle = lv_label_create(rowHeader);
    lv_label_set_text(lblTitle, (std::string(LV_SYMBOL_USB " ") + cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_SLOT2)).c_str());
    lv_obj_set_style_text_color(lblTitle, lv_color_white(), 0);
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_14, 0);

    auto* iface2 = cbdos::network::NetworkInterfaceManager::getInstance().getInterface(2);
    bool isConnected = iface2 && iface2->isReady();

    lv_obj_t* lblStatus = lv_label_create(m_cardUsb);
    if (isConnected) {
        uint8_t mac[6] = {0};
        char mac_str[32] = "N/A";
        if (iface2->getMacAddress(mac)) {
            snprintf(mac_str, sizeof(mac_str), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        }
        const char* alias = iface2->getAlias();
        const char* modeName = (iface2->getMode() == cbdos::network::InterfaceMode::EspNowLR) ? "ESP-NOW LR" : "ESP-NOW Normal";

        char info[160];
        snprintf(info, sizeof(info), cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_USB_INFO),
                 (alias && alias[0]) ? alias : cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_USB_MODEM), modeName, iface2->getChannel(), mac_str);
        lv_label_set_text(lblStatus, info);
        lv_obj_set_style_text_color(lblStatus, lv_color_hex(0x00E5FF), 0);
    } else {
        lv_label_set_text(lblStatus, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_USB_OFF));
        lv_obj_set_style_text_color(lblStatus, lv_color_hex(0x64748B), 0);
    }
    lv_obj_set_style_text_font(lblStatus, &lv_font_montserrat_12, 0);
}

void NetworkManagerView::updateModeVisibility() {
    bool isPowered = s_radioCfg.enabled && (s_radioCfg.mode != cbdos::radio::RadioMode::Off);

    if (m_boxWifiControls && lv_obj_is_valid(m_boxWifiControls)) {
        if (isPowered && s_radioCfg.mode == cbdos::radio::RadioMode::WifiSta) {
            lv_obj_remove_flag(m_boxWifiControls, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_boxWifiControls, LV_OBJ_FLAG_HIDDEN);
        }
    }

    if (m_boxMeshControls && lv_obj_is_valid(m_boxMeshControls)) {
        if (isPowered && (s_radioCfg.mode == cbdos::radio::RadioMode::EspNow || s_radioCfg.mode == cbdos::radio::RadioMode::EspNowLR)) {
            lv_obj_remove_flag(m_boxMeshControls, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_boxMeshControls, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void NetworkManagerView::radioPowerSwCb(lv_event_t* e) {
    auto* sw = (lv_obj_t*)lv_event_get_target(e);
    auto* view = static_cast<NetworkManagerView*>(lv_event_get_user_data(e));
    if (!sw || !view) return;

    bool enabled = lv_obj_has_state(sw, LV_STATE_CHECKED);
    s_radioCfg.enabled = enabled;
    if (!enabled) {
        s_radioCfg.mode = cbdos::radio::RadioMode::Off;
        cbdos::radio::setRadioPower(false);
        // Radio apagada a proposito: no reconectar WiFi en el arranque.
        ConfigManager::getInstance().setWifiAutoConnect(false);
    } else {
        s_radioCfg.mode = cbdos::radio::RadioMode::EspNow;
        cbdos::radio::setRadioPower(true);
        cbdos::radio::setMode(s_radioCfg.mode);
    }

    ConfigManager::getInstance().saveRadio(s_radioCfg);
    view->updateModeVisibility();
    UIManager::showToast(enabled ? cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_RADIO_ON) : cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_RADIO_OFF));
}

void NetworkManagerView::modeSelectCb(lv_event_t* e) {
    auto* dd = (lv_obj_t*)lv_event_get_target(e);
    auto* view = static_cast<NetworkManagerView*>(lv_event_get_user_data(e));
    if (!dd || !view) return;

    uint16_t sel = lv_dropdown_get_selected(dd);
    if (sel == 0) {
        s_radioCfg.mode = cbdos::radio::RadioMode::EspNow;
        s_radioCfg.enabled = true;
    } else if (sel == 1) {
        s_radioCfg.mode = cbdos::radio::RadioMode::EspNowLR;
        s_radioCfg.enabled = true;
    } else if (sel == 2) {
        s_radioCfg.mode = cbdos::radio::RadioMode::WifiSta;
        s_radioCfg.enabled = true;
    } else if (sel == 4) {
        s_radioCfg.mode = cbdos::radio::RadioMode::Off;
        s_radioCfg.enabled = false;
    }

    cbdos::radio::setMode(s_radioCfg.mode);
    ConfigManager::getInstance().saveRadio(s_radioCfg);
    view->updateModeVisibility();
    UIManager::showToast(cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_MODE_SAVED));
}


void NetworkManagerView::channelSliderCb(lv_event_t* e) {
    auto* sl = (lv_obj_t*)lv_event_get_target(e);
    auto* view = static_cast<NetworkManagerView*>(lv_event_get_user_data(e));
    if (!sl || !view) return;

    s_radioCfg.channel = static_cast<uint8_t>(lv_slider_get_value(sl));
    cbdos::radio::setChannel(s_radioCfg.channel);
    ConfigManager::getInstance().saveRadio(s_radioCfg);

    if (view->m_lblChannelVal && lv_obj_is_valid(view->m_lblChannelVal)) {
        char buf[32];
        snprintf(buf, sizeof(buf), cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_CH), s_radioCfg.channel);
        lv_label_set_text(view->m_lblChannelVal, buf);
    }
}

void NetworkManagerView::txPowerSliderCb(lv_event_t* e) {
    auto* sl = (lv_obj_t*)lv_event_get_target(e);
    auto* view = static_cast<NetworkManagerView*>(lv_event_get_user_data(e));
    if (!sl || !view) return;

    s_radioCfg.txPower = static_cast<int8_t>(lv_slider_get_value(sl));
    cbdos::radio::setTxPower(s_radioCfg.txPower);
    ConfigManager::getInstance().saveRadio(s_radioCfg);

    if (view->m_lblTxVal && lv_obj_is_valid(view->m_lblTxVal)) {
        char buf[32];
        snprintf(buf, sizeof(buf), cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_TX), s_radioCfg.txPower);
        lv_label_set_text(view->m_lblTxVal, buf);
    }
}

void NetworkManagerView::wifiScanBtnCb(lv_event_t* e) {
    auto* view = static_cast<NetworkManagerView*>(lv_event_get_user_data(e));
    if (!view) return;

    if (view->m_lblWifiScanStatus && lv_obj_is_valid(view->m_lblWifiScanStatus)) {
        lv_label_set_text(view->m_lblWifiScanStatus, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_SCANNING));
        lv_obj_set_style_text_color(view->m_lblWifiScanStatus, lv_palette_main(LV_PALETTE_CYAN), 0);
    }

    cbdos::radio::startWifiScan([](const std::vector<cbdos::radio::WifiApInfo>& aps, bool success) {
        s_scannedAps = aps;
        lv_async_call([](void* user_data) {
            auto* v = static_cast<NetworkManagerView*>(user_data);
            if (v) v->refreshWifiListUi();
        }, s_instance);
    });
}

void NetworkManagerView::refreshWifiListUi() {
    if (!m_wifiListContainer || !lv_obj_is_valid(m_wifiListContainer)) return;
    lv_obj_clean(m_wifiListContainer);

    if (s_scannedAps.empty()) {
        lv_obj_t* emptyLbl = lv_label_create(m_wifiListContainer);
        lv_label_set_text(emptyLbl, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_NO_APS));
        lv_obj_set_style_text_color(emptyLbl, lv_color_hex(0x64748B), 0);
        return;
    }

    for (size_t i = 0; i < s_scannedAps.size(); i++) {
        const auto& ap = s_scannedAps[i];

        lv_obj_t* card = lv_button_create(m_wifiListContainer);
        lv_obj_set_width(card, lv_pct(100));
        lv_obj_set_height(card, 44);
        DefaultTheme::applyButton(card, 8);
        lv_obj_set_user_data(card, (void*)(uintptr_t)i);
        lv_obj_add_event_cb(card, wifiApClickCb, LV_EVENT_CLICKED, (void*)(uintptr_t)i);

        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_hor(card, 10, 0);

        lv_obj_t* lblSsid = lv_label_create(card);
        char buf[64];
        snprintf(buf, sizeof(buf), "%s %s", ap.isEncrypted ? LV_SYMBOL_SETTINGS : LV_SYMBOL_WIFI, ap.ssid.c_str());
        lv_label_set_text(lblSsid, buf);
        lv_obj_set_style_text_color(lblSsid, lv_color_white(), 0);

        lv_obj_t* lblSignal = lv_label_create(card);
        char sig[24];
        snprintf(sig, sizeof(sig), "%d dBm", ap.rssi);
        lv_label_set_text(lblSignal, sig);
        lv_obj_set_style_text_color(lblSignal, lv_color_hex(0x00E5FF), 0);
    }
}

void NetworkManagerView::wifiApClickCb(lv_event_t* e) {
    uint32_t idx = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    if (idx >= s_scannedAps.size()) return;

    const auto& ap = s_scannedAps[idx];

    // Abrir diálogo de conexión
    const auto metrics = UiMetrics::current();
    lv_obj_t* modal = lv_obj_create(lv_screen_active());
    applyAdaptiveModalSize(modal, metrics, 420, 360);
    lv_obj_center(modal);
    lv_obj_set_style_bg_color(modal, lv_color_hex(0x131722), 0);
    lv_obj_set_style_border_color(modal, lv_color_hex(0x00E5FF), 0);
    lv_obj_set_style_border_width(modal, 2, 0);
    lv_obj_set_style_radius(modal, 12, 0);
    lv_obj_set_flex_flow(modal, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(modal, 12, 0);
    lv_obj_set_style_pad_row(modal, 8, 0);

    lv_obj_t* lblTitle = lv_label_create(modal);
    char t[64];
    snprintf(t, sizeof(t), cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_CONNECT_TO), ap.ssid.c_str());
    lv_label_set_text(lblTitle, t);
    lv_obj_set_style_text_color(lblTitle, lv_color_hex(0x00E5FF), 0);

    lv_obj_t* taPass = lv_textarea_create(modal);
    lv_obj_set_size(taPass, LV_PCT(100), 38);
    lv_textarea_set_placeholder_text(taPass, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_PASS_PH));
    lv_textarea_set_password_mode(taPass, true);
    lv_textarea_set_one_line(taPass, true);
    lv_obj_add_event_cb(taPass, [](lv_event_t* ev) {
        UIManager::attachKeyboard((lv_obj_t*)lv_event_get_target(ev));
    }, LV_EVENT_FOCUSED, nullptr);

    lv_obj_t* btnRow = lv_obj_create(modal);
    lv_obj_set_size(btnRow, LV_PCT(100), 40);
    lv_obj_set_style_bg_opa(btnRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btnRow, 0, 0);
    lv_obj_set_flex_flow(btnRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btnRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* btnCancel = lv_button_create(btnRow);
    lv_obj_set_size(btnCancel, LV_PCT(45), 36);
    lv_obj_set_style_bg_color(btnCancel, lv_color_hex(0x334155), 0);
    lv_obj_t* lblC = lv_label_create(btnCancel);
    lv_label_set_text(lblC, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::ST_CANCEL));
    lv_obj_center(lblC);
    lv_obj_add_event_cb(btnCancel, [](lv_event_t* ev) {
        lv_obj_t* m = (lv_obj_t*)lv_event_get_user_data(ev);
        UIManager::closeKeyboard();
        lv_obj_delete(m);
    }, LV_EVENT_CLICKED, modal);

    struct ConnCtx {
        std::string ssid;
        lv_obj_t* modal;
        lv_obj_t* taPass;
    };
    auto* ctx = new ConnCtx{ap.ssid, modal, taPass};

    lv_obj_t* btnConn = lv_button_create(btnRow);
    lv_obj_set_size(btnConn, LV_PCT(48), 36);
    lv_obj_set_style_bg_color(btnConn, lv_color_hex(0x00E5FF), 0);
    lv_obj_t* lblOk = lv_label_create(btnConn);
    lv_label_set_text(lblOk, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_CONNECT));
    lv_obj_set_style_text_color(lblOk, lv_color_black(), 0);
    lv_obj_center(lblOk);

    lv_obj_add_event_cb(btnConn, [](lv_event_t* ev) {
        auto* c = static_cast<ConnCtx*>(lv_event_get_user_data(ev));
        if (c) {
            const char* pass = lv_textarea_get_text(c->taPass);
            WiFiConfig cfg;
            cfg.ssid = c->ssid;
            cfg.password = pass ? pass : "";
            ConfigManager::getInstance().saveWiFi(cfg);
            // Marcar autoconexion: sin esto el arranque nunca reconecta
            // (antes lo hacia WiFiConfigView al guardar).
            ConfigManager::getInstance().setWifiAutoConnect(true);
            cbdos::network::connectWifi(cfg.ssid.c_str(), cfg.password.c_str());
            UIManager::showToast(cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_CONNECTING));
            UIManager::closeKeyboard();
            lv_obj_delete(c->modal);
            delete c;
        }
    }, LV_EVENT_CLICKED, ctx);
}

void NetworkManagerView::sweepBtnCb(lv_event_t* e) {
    auto* view = static_cast<NetworkManagerView*>(lv_event_get_user_data(e));
    if (!view) return;

    if (view->m_lblSweepStatus && lv_obj_is_valid(view->m_lblSweepStatus)) {
        lv_label_set_text(view->m_lblSweepStatus, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_SWEEPING));
        lv_obj_set_style_text_color(view->m_lblSweepStatus, lv_palette_main(LV_PALETTE_CYAN), 0);
    }

    cbdos::radio::startChannelSweep([](uint8_t currentChannel, uint8_t totalChannels, const std::vector<cbdos::radio::DiscoveredNode>& nodes, bool finished) {
        if (finished) {
            s_sweepNodes = nodes;
            lv_async_call([](void* user_data) {
                auto* v = static_cast<NetworkManagerView*>(user_data);
                if (v) v->refreshSweepListUi();
            }, s_instance);
        }
    });
}

void NetworkManagerView::refreshSweepListUi() {
    if (!m_sweepListContainer || !lv_obj_is_valid(m_sweepListContainer)) return;
    lv_obj_clean(m_sweepListContainer);

    if (m_lblSweepStatus && lv_obj_is_valid(m_lblSweepStatus)) {
        char buf[64];
        snprintf(buf, sizeof(buf), cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::NET_SWEEP_DONE), s_sweepNodes.size());
        lv_label_set_text(m_lblSweepStatus, buf);
        lv_obj_set_style_text_color(m_lblSweepStatus, lv_color_hex(0x10B981), 0);
    }

    for (const auto& node : s_sweepNodes) {
        lv_obj_t* card = lv_obj_create(m_sweepListContainer);
        lv_obj_set_size(card, LV_PCT(100), 40);
        lv_obj_set_style_bg_color(card, lv_color_hex(0x161C28), 0);
        lv_obj_set_style_border_color(card, lv_color_hex(0x28334A), 0);
        lv_obj_set_style_border_width(card, 1, 0);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t* lbl = lv_label_create(card);
        char info[64];
        snprintf(info, sizeof(info), "Nodo 0x%04X (Ch %u)", node.short_id, node.channel);
        lv_label_set_text(lbl, info);
        lv_obj_set_style_text_color(lbl, lv_color_white(), 0);

        lv_obj_t* lblRssi = lv_label_create(card);
        char rssi[24];
        snprintf(rssi, sizeof(rssi), "%d dBm", node.rssi);
        lv_label_set_text(lblRssi, rssi);
        lv_obj_set_style_text_color(lblRssi, lv_color_hex(0x00E5FF), 0);
    }
}

} // namespace ui
} // namespace cbdos
