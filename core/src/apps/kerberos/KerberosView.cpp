#include "KerberosView.hpp"
#include "../../ui/themes/DefaultTheme.h"
#include "../../ui/UIManager.hpp"
#include "../../ui/UiMetrics.hpp"
#include "../../ui/modals/UsbModal.hpp"
#include "../../ui/components/HeaderBar.hpp"
#include "cbdos/hid.hpp"
#include "cbdos/system.hpp"
#include "cbdos/time.hpp"
#include "cbdos/usb_manager.hpp"
#include <cstdio>
#include <cstring>

namespace cbdos {
namespace ui {

namespace {
constexpr time_t kMinValidEpoch = 1700000000;  // 2023-11-14

const char* usbModeName(cbdos::usb::UsbMode mode) {
    switch (mode) {
        case cbdos::usb::UsbMode::Host: return "HOST";
        case cbdos::usb::UsbMode::Cdc:  return "CDC";
        case cbdos::usb::UsbMode::Fido: return "FIDO2";
        case cbdos::usb::UsbMode::Hid:  return "HID";
    }
    return "USB";
}
}  // namespace

KerberosView::KerberosView()
    : BaseView("Kerberos") {
}

bool KerberosView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    UIManager::getInstance().getHeaderBar().setTitle("Kerberos FIDO2");
    UIManager::getInstance().getHeaderBar().showWifi(false);

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(m_container, DefaultTheme::getBgColor(), 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 6, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_container, 6, 0);
    DefaultTheme::disableScroll(m_container);

    security::KerberosManager::instance().init();
    auto usbMode = cbdos::usb::UsbManager::getInstance().getBootMode();
    if (usbMode == cbdos::usb::UsbMode::Fido || usbMode == cbdos::usb::UsbMode::Hid) {
        cbdos::hid::enable();
    } else {
        UIManager::showToast("Activa modo HID o FIDO2 en Modo USB");
    }

    buildStatusBar(m_container);
    buildTabs(m_container);

    m_lastAccountsRev = 0;
    m_lastTotpRev = 0;
    m_lastTotpStep = 0;
    m_lastTotpSec = -1;
    m_lastPktCount = UINT32_MAX;
    m_lastCtr = UINT32_MAX;
    updateUIState();

    return true;
}

void KerberosView::onDestroy() {
    closeAddTotpModal();
    UIManager::closeKeyboard();
    m_lblUsbStatus = nullptr;
    m_lblPinBadge = nullptr;
    m_btnMode = nullptr;
    m_tabview = nullptr;
    m_lblAccountsHeader = nullptr;
    m_accountsList = nullptr;
    m_btnWipe = nullptr;
    m_lblWipe = nullptr;
    m_lblTotpTimer = nullptr;
    m_totpList = nullptr;
    m_totpCodeLabels.clear();
    m_lblPinStatus = nullptr;
    m_taPin = nullptr;
    m_btnClearPin = nullptr;
    m_lblClearPin = nullptr;
    m_cachedAccounts.clear();
    m_cachedTotp.clear();
    BaseView::onDestroy();
}

void KerberosView::onShow() {
    BaseView::onShow();
    UIManager::getInstance().getHeaderBar().setTitle("Kerberos FIDO2");
    UIManager::getInstance().getHeaderBar().showWifi(false);
    updateUIState();
}

void KerberosView::onHide() {
    closeAddTotpModal();
    UIManager::closeKeyboard();
    BaseView::onHide();
}

void KerberosView::onUpdate() {
    updateUIState();
}

void KerberosView::onThemeChanged(cbdos::theme::ThemeType, const cbdos::theme::ThemePalette&) {
    if (m_container && lv_obj_is_valid(m_container)) {
        lv_obj_set_style_bg_color(m_container, DefaultTheme::getBgColor(), 0);
    }
}

void KerberosView::buildStatusBar(lv_obj_t* parent) {
    lv_obj_t* row = lv_obj_create(parent);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    DefaultTheme::applySunkenCard(row, 10);
    lv_obj_set_style_pad_all(row, 8, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 6, 0);
    DefaultTheme::disableScroll(row);

    lv_obj_t* lblTitle = lv_label_create(row);
    lv_label_set_text(lblTitle, LV_SYMBOL_USB " KERBEROS");
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblTitle, lv_color_hex(0x00E5FF), 0);

    m_lblUsbStatus = lv_label_create(row);
    lv_label_set_text(m_lblUsbStatus, "Listo");
    lv_obj_set_flex_grow(m_lblUsbStatus, 1);
    lv_obj_set_style_text_align(m_lblUsbStatus, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(m_lblUsbStatus, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblUsbStatus, lv_color_hex(0xFBBF24), 0);

    m_lblPinBadge = lv_label_create(row);
    lv_label_set_text(m_lblPinBadge, "PIN: OFF");
    lv_obj_set_style_text_font(m_lblPinBadge, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblPinBadge, lv_color_hex(0x94A3B8), 0);

    auto usbMode = cbdos::usb::UsbManager::getInstance().getBootMode();
    if (usbMode != cbdos::usb::UsbMode::Fido && usbMode != cbdos::usb::UsbMode::Hid) {
        m_btnMode = lv_button_create(row);
        DefaultTheme::applyButton(m_btnMode, 8);
        lv_obj_set_style_pad_hor(m_btnMode, 8, 0);
        lv_obj_set_style_pad_ver(m_btnMode, 4, 0);
        lv_obj_t* bl = lv_label_create(m_btnMode);
        lv_label_set_text(bl, "Modo USB");
        lv_obj_set_style_text_font(bl, &lv_font_montserrat_12, 0);
        lv_obj_center(bl);
        lv_obj_add_event_cb(m_btnMode, openUsbModalCb, LV_EVENT_CLICKED, this);
    }
}

void KerberosView::buildTabs(lv_obj_t* parent) {
    m_tabview = lv_tabview_create(parent);
    lv_tabview_set_tab_bar_position(m_tabview, LV_DIR_TOP);
    lv_tabview_set_tab_bar_size(m_tabview, 36);
    lv_obj_set_size(m_tabview, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_grow(m_tabview, 1);
    lv_obj_set_style_bg_opa(m_tabview, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_tabview, 0, 0);

    lv_obj_t* tabBar = lv_tabview_get_tab_bar(m_tabview);
    DefaultTheme::applySunkenCard(tabBar, 10);

    lv_obj_t* tPasskeys = lv_tabview_add_tab(m_tabview, "Passkeys");
    lv_obj_t* tTotp = lv_tabview_add_tab(m_tabview, "2FA TOTP");
    lv_obj_t* tPin = lv_tabview_add_tab(m_tabview, "PIN FIDO2");

    lv_obj_t* content = lv_tabview_get_content(m_tabview);
    DefaultTheme::disableScroll(content);

    buildPasskeysTab(tPasskeys);
    buildTotpTab(tTotp);
    buildPinTab(tPin);
}

void KerberosView::buildPasskeysTab(lv_obj_t* tab) {
    lv_obj_set_flex_flow(tab, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(tab, 6, 0);
    lv_obj_set_style_pad_row(tab, 8, 0);
    DefaultTheme::disableScroll(tab);

    lv_obj_t* header = lv_obj_create(tab);
    lv_obj_set_size(header, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(header);

    m_lblAccountsHeader = lv_label_create(header);
    lv_label_set_text(m_lblAccountsHeader, "Passkeys (0) | Firmas: 0");
    lv_obj_set_style_text_font(m_lblAccountsHeader, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblAccountsHeader, lv_color_hex(0xCBD5E1), 0);

    m_btnWipe = lv_button_create(header);
    lv_obj_set_style_bg_color(m_btnWipe, lv_color_hex(0x334155), 0);
    lv_obj_set_style_radius(m_btnWipe, 8, 0);
    lv_obj_set_style_pad_hor(m_btnWipe, 10, 0);
    lv_obj_set_style_pad_ver(m_btnWipe, 6, 0);
    lv_obj_add_event_cb(m_btnWipe, wipeBtnCb, LV_EVENT_CLICKED, this);

    m_lblWipe = lv_label_create(m_btnWipe);
    lv_label_set_text(m_lblWipe, "Borrar Todo");
    lv_obj_set_style_text_font(m_lblWipe, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblWipe, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(m_lblWipe);

    m_accountsList = lv_obj_create(tab);
    lv_obj_set_size(m_accountsList, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_grow(m_accountsList, 1);
    lv_obj_set_style_bg_opa(m_accountsList, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_accountsList, 0, 0);
    lv_obj_set_style_pad_all(m_accountsList, 0, 0);
    lv_obj_set_flex_flow(m_accountsList, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_accountsList, 6, 0);
    lv_obj_set_scroll_dir(m_accountsList, LV_DIR_VER);
}

void KerberosView::buildTotpTab(lv_obj_t* tab) {
    lv_obj_set_flex_flow(tab, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(tab, 6, 0);
    lv_obj_set_style_pad_row(tab, 8, 0);
    DefaultTheme::disableScroll(tab);

    lv_obj_t* header = lv_obj_create(tab);
    lv_obj_set_size(header, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(header);

    m_lblTotpTimer = lv_label_create(header);
    lv_label_set_text(m_lblTotpTimer, "Reloj sin sincronizar");
    lv_obj_set_style_text_font(m_lblTotpTimer, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblTotpTimer, lv_color_hex(0xFBBF24), 0);

    lv_obj_t* btnAdd = lv_button_create(header);
    lv_obj_set_style_bg_color(btnAdd, lv_color_hex(0x0284C7), 0);
    lv_obj_set_style_radius(btnAdd, 8, 0);
    lv_obj_set_style_pad_hor(btnAdd, 10, 0);
    lv_obj_set_style_pad_ver(btnAdd, 6, 0);
    lv_obj_add_event_cb(btnAdd, openAddTotpCb, LV_EVENT_CLICKED, this);

    lv_obj_t* lblAdd = lv_label_create(btnAdd);
    lv_label_set_text(lblAdd, LV_SYMBOL_PLUS " Nuevo");
    lv_obj_set_style_text_font(lblAdd, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblAdd, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(lblAdd);

    m_totpList = lv_obj_create(tab);
    lv_obj_set_size(m_totpList, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_grow(m_totpList, 1);
    lv_obj_set_style_bg_opa(m_totpList, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_totpList, 0, 0);
    lv_obj_set_style_pad_all(m_totpList, 0, 0);
    lv_obj_set_flex_flow(m_totpList, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_totpList, 6, 0);
    lv_obj_set_scroll_dir(m_totpList, LV_DIR_VER);
}

void KerberosView::buildPinTab(lv_obj_t* tab) {
    lv_obj_set_flex_flow(tab, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(tab, 6, 0);
    lv_obj_set_style_pad_row(tab, 8, 0);
    DefaultTheme::disableScroll(tab);

    lv_obj_t* card = lv_obj_create(tab);
    lv_obj_set_size(card, LV_PCT(100), LV_SIZE_CONTENT);
    DefaultTheme::applySunkenCard(card, 12);
    lv_obj_set_style_pad_all(card, 12, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 10, 0);
    DefaultTheme::disableScroll(card);

    lv_obj_t* lblTitle = lv_label_create(card);
    lv_label_set_text(lblTitle, "PIN de Seguridad FIDO2 (CTAP2)");
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblTitle, lv_color_hex(0xFFFFFF), 0);

    m_lblPinStatus = lv_label_create(card);
    lv_label_set_text(m_lblPinStatus, "Estado: Sin PIN configurado");
    lv_obj_set_style_text_font(m_lblPinStatus, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblPinStatus, lv_color_hex(0xFBBF24), 0);

    m_taPin = lv_textarea_create(card);
    lv_obj_set_width(m_taPin, LV_PCT(100));
    lv_textarea_set_one_line(m_taPin, true);
    lv_textarea_set_password_mode(m_taPin, true);
    lv_textarea_set_max_length(m_taPin, 63);
    lv_textarea_set_placeholder_text(m_taPin, "Nuevo PIN (4 a 63 caracteres)");
    UIManager::attachKeyboard(m_taPin);

    lv_obj_t* btnRow = lv_obj_create(card);
    lv_obj_set_size(btnRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(btnRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btnRow, 0, 0);
    lv_obj_set_style_pad_all(btnRow, 0, 0);
    lv_obj_set_flex_flow(btnRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(btnRow, 10, 0);
    DefaultTheme::disableScroll(btnRow);

    lv_obj_t* btnSave = lv_button_create(btnRow);
    lv_obj_set_flex_grow(btnSave, 1);
    lv_obj_set_height(btnSave, 40);
    lv_obj_set_style_bg_color(btnSave, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_radius(btnSave, 8, 0);
    lv_obj_add_event_cb(btnSave, savePinCb, LV_EVENT_CLICKED, this);

    lv_obj_t* lblSave = lv_label_create(btnSave);
    lv_label_set_text(lblSave, LV_SYMBOL_OK " Guardar PIN");
    lv_obj_set_style_text_font(lblSave, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblSave, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(lblSave);

    m_btnClearPin = lv_button_create(btnRow);
    lv_obj_set_flex_grow(m_btnClearPin, 1);
    lv_obj_set_height(m_btnClearPin, 40);
    lv_obj_set_style_bg_color(m_btnClearPin, lv_color_hex(0x334155), 0);
    lv_obj_set_style_radius(m_btnClearPin, 8, 0);
    lv_obj_add_event_cb(m_btnClearPin, clearPinCb, LV_EVENT_CLICKED, this);

    m_lblClearPin = lv_label_create(m_btnClearPin);
    lv_label_set_text(m_lblClearPin, LV_SYMBOL_TRASH " Quitar PIN");
    lv_obj_set_style_text_font(m_lblClearPin, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblClearPin, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(m_lblClearPin);
}

void KerberosView::rebuildAccountsList() {
    if (!m_accountsList || !lv_obj_is_valid(m_accountsList)) return;
    lv_obj_clean(m_accountsList);

    m_cachedAccounts = security::KerberosManager::instance().listAccounts();
    if (m_cachedAccounts.empty()) {
        lv_obj_t* emptyLbl = lv_label_create(m_accountsList);
        lv_label_set_text(emptyLbl, "No hay cuentas registradas.\nRegistra tu llave en un sitio WebAuthn.");
        lv_obj_set_width(emptyLbl, LV_PCT(100));
        lv_label_set_long_mode(emptyLbl, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_align(emptyLbl, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(emptyLbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(emptyLbl, lv_color_hex(0x64748B), 0);
        lv_obj_set_style_pad_top(emptyLbl, 24, 0);
        return;
    }

    for (size_t i = 0; i < m_cachedAccounts.size(); i++) {
        const auto& acc = m_cachedAccounts[i];

        lv_obj_t* row = lv_obj_create(m_accountsList);
        lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_bg_color(row, lv_color_hex(0x1E293B), 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x334155), 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_radius(row, 10, 0);
        lv_obj_set_style_pad_all(row, 10, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, 8, 0);
        DefaultTheme::disableScroll(row);

        lv_obj_t* textCol = lv_obj_create(row);
        lv_obj_set_size(textCol, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_grow(textCol, 1);
        lv_obj_set_style_bg_opa(textCol, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(textCol, 0, 0);
        lv_obj_set_style_pad_all(textCol, 0, 0);
        lv_obj_set_flex_flow(textCol, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(textCol, 2, 0);
        DefaultTheme::disableScroll(textCol);

        char line1[96];
        snprintf(line1, sizeof(line1), "%s  [%s]",
                 acc.userName.empty() ? "(sin usuario)" : acc.userName.c_str(),
                 acc.isResident ? "Passkey" : "WebAuthn");
        lv_obj_t* l1 = lv_label_create(textCol);
        lv_label_set_text(l1, line1);
        lv_obj_set_width(l1, LV_PCT(100));
        lv_label_set_long_mode(l1, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(l1, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(l1, lv_color_hex(0xFFFFFF), 0);

        char line2[128];
        snprintf(line2, sizeof(line2), "%s | Usos: %lu",
                 acc.rpId.empty() ? "Sitio desconocido" : acc.rpId.c_str(),
                 (unsigned long)acc.signCount);
        lv_obj_t* l2 = lv_label_create(textCol);
        lv_label_set_text(l2, line2);
        lv_obj_set_width(l2, LV_PCT(100));
        lv_label_set_long_mode(l2, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(l2, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(l2, lv_color_hex(0x94A3B8), 0);

        lv_obj_t* btnDel = lv_button_create(row);
        lv_obj_set_size(btnDel, 36, 36);
        lv_obj_set_style_bg_color(btnDel, lv_color_hex(0xEF4444), 0);
        lv_obj_set_style_radius(btnDel, 8, 0);
        lv_obj_set_user_data(btnDel, (void*)(uintptr_t)i);
        lv_obj_add_event_cb(btnDel, deleteAccountCb, LV_EVENT_CLICKED, this);

        lv_obj_t* delIcon = lv_label_create(btnDel);
        lv_label_set_text(delIcon, LV_SYMBOL_TRASH);
        lv_obj_set_style_text_font(delIcon, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(delIcon, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(delIcon);
    }
}

void KerberosView::rebuildTotpList() {
    if (!m_totpList || !lv_obj_is_valid(m_totpList)) return;
    lv_obj_clean(m_totpList);
    m_totpCodeLabels.clear();

    m_cachedTotp = security::TotpManager::instance().listEntries();
    if (m_cachedTotp.empty()) {
        lv_obj_t* emptyLbl = lv_label_create(m_totpList);
        lv_label_set_text(emptyLbl, "No hay codigos 2FA TOTP.\nPulsa '+ Nuevo' para agregar un secreto Base32.");
        lv_obj_set_width(emptyLbl, LV_PCT(100));
        lv_label_set_long_mode(emptyLbl, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_align(emptyLbl, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(emptyLbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(emptyLbl, lv_color_hex(0x64748B), 0);
        lv_obj_set_style_pad_top(emptyLbl, 24, 0);
        return;
    }

    for (size_t i = 0; i < m_cachedTotp.size(); i++) {
        const auto& e = m_cachedTotp[i];

        lv_obj_t* row = lv_obj_create(m_totpList);
        lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_bg_color(row, lv_color_hex(0x1E293B), 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x334155), 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_radius(row, 10, 0);
        lv_obj_set_style_pad_all(row, 10, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, 6, 0);
        DefaultTheme::disableScroll(row);

        lv_obj_t* textCol = lv_obj_create(row);
        lv_obj_set_size(textCol, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_grow(textCol, 1);
        lv_obj_set_style_bg_opa(textCol, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(textCol, 0, 0);
        lv_obj_set_style_pad_all(textCol, 0, 0);
        lv_obj_set_flex_flow(textCol, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(textCol, 2, 0);
        DefaultTheme::disableScroll(textCol);

        lv_obj_t* lblName = lv_label_create(textCol);
        lv_label_set_text(lblName, e.label.c_str());
        lv_obj_set_width(lblName, LV_PCT(100));
        lv_label_set_long_mode(lblName, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(lblName, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblName, lv_color_hex(0x94A3B8), 0);

        lv_obj_t* lblCode = lv_label_create(textCol);
        lv_label_set_text(lblCode, "--- ---");
        lv_obj_set_style_text_font(lblCode, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(lblCode, lv_color_hex(0x00E5FF), 0);
        m_totpCodeLabels.push_back(lblCode);

        lv_obj_t* btnType = lv_button_create(row);
        lv_obj_set_size(btnType, 40, 36);
        lv_obj_set_style_bg_color(btnType, lv_color_hex(0x0284C7), 0);
        lv_obj_set_style_radius(btnType, 8, 0);
        lv_obj_set_user_data(btnType, (void*)(uintptr_t)i);
        lv_obj_add_event_cb(btnType, typeTotpCb, LV_EVENT_CLICKED, this);

        lv_obj_t* typeIcon = lv_label_create(btnType);
        lv_label_set_text(typeIcon, LV_SYMBOL_KEYBOARD);
        lv_obj_set_style_text_font(typeIcon, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(typeIcon, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(typeIcon);

        lv_obj_t* btnDel = lv_button_create(row);
        lv_obj_set_size(btnDel, 36, 36);
        lv_obj_set_style_bg_color(btnDel, lv_color_hex(0xEF4444), 0);
        lv_obj_set_style_radius(btnDel, 8, 0);
        lv_obj_set_user_data(btnDel, (void*)(uintptr_t)i);
        lv_obj_add_event_cb(btnDel, deleteTotpCb, LV_EVENT_CLICKED, this);

        lv_obj_t* delIcon = lv_label_create(btnDel);
        lv_label_set_text(delIcon, LV_SYMBOL_TRASH);
        lv_obj_set_style_text_font(delIcon, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(delIcon, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(delIcon);
    }

    m_lastTotpStep = 0;
    updateTotpCodes(cbdos::time::getEpoch());
}

void KerberosView::updateTotpCodes(time_t now) {
    bool synced = (now >= kMinValidEpoch);
    if (!synced) {
        for (lv_obj_t* lbl : m_totpCodeLabels) {
            if (lbl && lv_obj_is_valid(lbl)) {
                lv_label_set_text(lbl, "--- ---");
                lv_obj_set_style_text_color(lbl, lv_color_hex(0x64748B), 0);
            }
        }
        return;
    }

    for (size_t i = 0; i < m_cachedTotp.size() && i < m_totpCodeLabels.size(); i++) {
        lv_obj_t* lbl = m_totpCodeLabels[i];
        if (!lbl || !lv_obj_is_valid(lbl)) continue;
        uint32_t code = 0;
        if (security::TotpManager::computeTotp6(m_cachedTotp[i].secret, m_cachedTotp[i].secretLen, (uint64_t)now, &code)) {
            char buf[16];
            snprintf(buf, sizeof(buf), "%03lu %03lu", (unsigned long)(code / 1000U), (unsigned long)(code % 1000U));
            lv_label_set_text(lbl, buf);
            lv_obj_set_style_text_color(lbl, lv_color_hex(0x00E5FF), 0);
        }
    }
}

void KerberosView::refreshPinUi() {
    uint8_t retries = 8;
    bool set = security::KerberosManager::instance().isPinSet(&retries);

    if (m_lblPinBadge && lv_obj_is_valid(m_lblPinBadge)) {
        lv_label_set_text(m_lblPinBadge, set ? "PIN: ON" : "PIN: OFF");
        lv_obj_set_style_text_color(m_lblPinBadge, set ? lv_color_hex(0x10B981) : lv_color_hex(0x94A3B8), 0);
    }

    if (m_lblPinStatus && lv_obj_is_valid(m_lblPinStatus)) {
        if (!set) {
            lv_label_set_text(m_lblPinStatus, "Estado: Sin PIN configurado");
            lv_obj_set_style_text_color(m_lblPinStatus, lv_color_hex(0xFBBF24), 0);
        } else if (retries == 0) {
            lv_label_set_text(m_lblPinStatus, "Estado: PIN BLOQUEADO (0/8)");
            lv_obj_set_style_text_color(m_lblPinStatus, lv_color_hex(0xEF4444), 0);
        } else {
            char buf[64];
            snprintf(buf, sizeof(buf), "Estado: PIN Activo (Intentos: %u/8)", (unsigned)retries);
            lv_label_set_text(m_lblPinStatus, buf);
            lv_obj_set_style_text_color(m_lblPinStatus, lv_color_hex(0x10B981), 0);
        }
    }
}

void KerberosView::resetWipeConfirm() {
    m_confirmWipe = false;
    if (m_btnWipe && lv_obj_is_valid(m_btnWipe)) {
        lv_obj_set_style_bg_color(m_btnWipe, lv_color_hex(0x334155), 0);
    }
    if (m_lblWipe && lv_obj_is_valid(m_lblWipe)) {
        lv_label_set_text(m_lblWipe, "Borrar Todo");
    }
}

void KerberosView::resetPinClearConfirm() {
    m_confirmClearPin = false;
    if (m_btnClearPin && lv_obj_is_valid(m_btnClearPin)) {
        lv_obj_set_style_bg_color(m_btnClearPin, lv_color_hex(0x334155), 0);
    }
    if (m_lblClearPin && lv_obj_is_valid(m_lblClearPin)) {
        lv_label_set_text(m_lblClearPin, LV_SYMBOL_TRASH " Quitar PIN");
    }
}

void KerberosView::openAddTotpModal() {
    closeAddTotpModal();
    const auto metrics = UiMetrics::current();

    m_addTotpMask = lv_obj_create(lv_layer_top());
    lv_obj_set_size(m_addTotpMask, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(m_addTotpMask, 0, 0);
    lv_obj_set_style_bg_color(m_addTotpMask, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(m_addTotpMask, LV_OPA_80, 0);
    lv_obj_set_style_border_width(m_addTotpMask, 0, 0);
    lv_obj_set_style_pad_all(m_addTotpMask, 10, 0);
    DefaultTheme::disableScroll(m_addTotpMask);

    lv_obj_t* card = lv_obj_create(m_addTotpMask);
    applyAdaptiveModalSize(card, metrics, 420, 260);
    DefaultTheme::applyRaisedCard(card, 14);
    // Alineado arriba para que el teclado virtual inferior no tape los campos
    lv_obj_align(card, LV_ALIGN_TOP_MID, 0, 8);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(card, 12, 0);
    lv_obj_set_style_pad_row(card, 8, 0);
    DefaultTheme::disableScroll(card);

    lv_obj_t* title = lv_label_create(card);
    lv_label_set_text(title, LV_SYMBOL_PLUS " Agregar Codigo 2FA TOTP");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0x00E5FF), 0);

    m_taTotpLabel = lv_textarea_create(card);
    lv_obj_set_width(m_taTotpLabel, LV_PCT(100));
    lv_textarea_set_one_line(m_taTotpLabel, true);
    lv_textarea_set_max_length(m_taTotpLabel, 48);
    lv_textarea_set_placeholder_text(m_taTotpLabel, "Nombre (ej. GitHub)");
    UIManager::attachKeyboard(m_taTotpLabel);

    m_taTotpSecret = lv_textarea_create(card);
    lv_obj_set_width(m_taTotpSecret, LV_PCT(100));
    lv_textarea_set_one_line(m_taTotpSecret, true);
    lv_textarea_set_max_length(m_taTotpSecret, 192);
    lv_textarea_set_placeholder_text(m_taTotpSecret, "Secreto Base32 o URI otpauth://");
    UIManager::attachKeyboard(m_taTotpSecret);

    lv_obj_t* btnRow = lv_obj_create(card);
    lv_obj_set_size(btnRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(btnRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btnRow, 0, 0);
    lv_obj_set_style_pad_all(btnRow, 0, 0);
    lv_obj_set_flex_flow(btnRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(btnRow, 10, 0);
    DefaultTheme::disableScroll(btnRow);

    lv_obj_t* btnCancel = lv_button_create(btnRow);
    lv_obj_set_flex_grow(btnCancel, 1);
    lv_obj_set_height(btnCancel, 38);
    DefaultTheme::applyButton(btnCancel, 8);
    lv_obj_add_event_cb(btnCancel, cancelAddTotpCb, LV_EVENT_CLICKED, this);

    lv_obj_t* lblCancel = lv_label_create(btnCancel);
    lv_label_set_text(lblCancel, "Cancelar");
    lv_obj_set_style_text_font(lblCancel, &lv_font_montserrat_12, 0);
    lv_obj_center(lblCancel);

    lv_obj_t* btnSave = lv_button_create(btnRow);
    lv_obj_set_flex_grow(btnSave, 1);
    lv_obj_set_height(btnSave, 38);
    lv_obj_set_style_bg_color(btnSave, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_radius(btnSave, 8, 0);
    lv_obj_add_event_cb(btnSave, saveAddTotpCb, LV_EVENT_CLICKED, this);

    lv_obj_t* lblSave = lv_label_create(btnSave);
    lv_label_set_text(lblSave, LV_SYMBOL_OK " Guardar");
    lv_obj_set_style_text_font(lblSave, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblSave, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(lblSave);
}

void KerberosView::closeAddTotpModal() {
    UIManager::closeKeyboard();
    if (m_addTotpMask && lv_obj_is_valid(m_addTotpMask)) {
        lv_obj_delete_async(m_addTotpMask);
    }
    m_addTotpMask = nullptr;
    m_taTotpLabel = nullptr;
    m_taTotpSecret = nullptr;
}

void KerberosView::updateUIState() {
    auto& mgr = security::KerberosManager::instance();
    uint32_t pkts = mgr.getPacketsReceivedCount();
    uint32_t ctr = mgr.getSignatureCounter();
    uint32_t accRev = mgr.getAccountsRevision();
    uint32_t totpRev = security::TotpManager::instance().getRevision();

    uint32_t nowMs = cbdos::system::getTimeMs();
    if (m_confirmWipe && (nowMs - m_confirmWipeMs > 4000)) {
        resetWipeConfirm();
    }
    if (m_confirmClearPin && (nowMs - m_confirmClearPinMs > 4000)) {
        resetPinClearConfirm();
    }

    bool accountsChanged = (accRev != m_lastAccountsRev);
    if (accountsChanged) {
        m_lastAccountsRev = accRev;
        rebuildAccountsList();
        refreshPinUi();
    }

    if (m_lblUsbStatus && pkts != m_lastPktCount) {
        m_lastPktCount = pkts;
        auto usbMode = cbdos::usb::UsbManager::getInstance().getBootMode();
        if (usbMode != cbdos::usb::UsbMode::Fido && usbMode != cbdos::usb::UsbMode::Hid) {
            char buf[48];
            snprintf(buf, sizeof(buf), "Modo %s", usbModeName(usbMode));
            lv_label_set_text(m_lblUsbStatus, buf);
            lv_obj_set_style_text_color(m_lblUsbStatus, lv_color_hex(0xEF4444), 0);
        } else if (pkts > 0) {
            char sbuf[48];
            snprintf(sbuf, sizeof(sbuf), "USB Activo (%lu)", (unsigned long)pkts);
            lv_label_set_text(m_lblUsbStatus, sbuf);
            lv_obj_set_style_text_color(m_lblUsbStatus, lv_color_hex(0x10B981), 0);
        } else {
            lv_label_set_text(m_lblUsbStatus, "Listo");
            lv_obj_set_style_text_color(m_lblUsbStatus, lv_color_hex(0xFBBF24), 0);
        }
    }

    if (m_lblAccountsHeader && (ctr != m_lastCtr || accountsChanged)) {
        m_lastCtr = ctr;
        char cbuf[64];
        snprintf(cbuf, sizeof(cbuf), "Passkeys (%u) | Firmas: %lu",
                 (unsigned)m_cachedAccounts.size(),
                 (unsigned long)ctr);
        lv_label_set_text(m_lblAccountsHeader, cbuf);
    }

    if (totpRev != m_lastTotpRev) {
        m_lastTotpRev = totpRev;
        rebuildTotpList();
    }

    time_t now = cbdos::time::getEpoch();
    if (now != m_lastTotpSec) {
        m_lastTotpSec = now;
        bool synced = (now >= kMinValidEpoch);
        if (m_lblTotpTimer && lv_obj_is_valid(m_lblTotpTimer)) {
            if (synced) {
                int rem = 30 - (int)(now % 30);
                char tbuf[48];
                snprintf(tbuf, sizeof(tbuf), "Codigo: %ds", rem);
                lv_label_set_text(m_lblTotpTimer, tbuf);
                lv_obj_set_style_text_color(m_lblTotpTimer,
                    rem <= 5 ? lv_color_hex(0xEF4444) : lv_color_hex(0x10B981), 0);
            } else {
                lv_label_set_text(m_lblTotpTimer, "Reloj sin sincronizar");
                lv_obj_set_style_text_color(m_lblTotpTimer, lv_color_hex(0xFBBF24), 0);
            }
        }
        uint64_t step = synced ? ((uint64_t)now / 30ULL) : 0;
        if (step != m_lastTotpStep || synced != m_lastClockSynced) {
            m_lastTotpStep = step;
            m_lastClockSynced = synced;
            updateTotpCodes(now);
        }
    }
}

void KerberosView::openUsbModalCb(lv_event_t* e) {
    (void)e;
    UsbModal::show();
}

void KerberosView::wipeBtnCb(lv_event_t* e) {
    auto* self = static_cast<KerberosView*>(lv_event_get_user_data(e));
    if (!self) return;
    if (self->m_cachedAccounts.empty()) {
        UIManager::showToast("No hay cuentas que borrar");
        return;
    }
    if (!self->m_confirmWipe) {
        self->m_confirmWipe = true;
        self->m_confirmWipeMs = cbdos::system::getTimeMs();
        if (self->m_btnWipe && lv_obj_is_valid(self->m_btnWipe)) {
            lv_obj_set_style_bg_color(self->m_btnWipe, lv_color_hex(0xEF4444), 0);
        }
        if (self->m_lblWipe && lv_obj_is_valid(self->m_lblWipe)) {
            lv_label_set_text(self->m_lblWipe, "Confirmar?");
        }
        return;
    }
    self->resetWipeConfirm();
    security::KerberosManager::instance().wipeAllAccounts();
    UIManager::showToast("Cuentas borradas");
    self->updateUIState();
}

void KerberosView::deleteAccountCb(lv_event_t* e) {
    auto* self = static_cast<KerberosView*>(lv_event_get_user_data(e));
    lv_obj_t* btn = (lv_obj_t*)lv_event_get_target(e);
    if (!self || !btn) return;
    size_t idx = (size_t)(uintptr_t)lv_obj_get_user_data(btn);
    if (idx >= self->m_cachedAccounts.size()) return;
    const auto& acc = self->m_cachedAccounts[idx];
    if (security::KerberosManager::instance().deleteAccount(acc.id, acc.idLen)) {
        UIManager::showToast("Cuenta revocada");
        self->updateUIState();
    }
}

void KerberosView::openAddTotpCb(lv_event_t* e) {
    auto* self = static_cast<KerberosView*>(lv_event_get_user_data(e));
    if (self) self->openAddTotpModal();
}

void KerberosView::cancelAddTotpCb(lv_event_t* e) {
    auto* self = static_cast<KerberosView*>(lv_event_get_user_data(e));
    if (self) self->closeAddTotpModal();
}

void KerberosView::saveAddTotpCb(lv_event_t* e) {
    auto* self = static_cast<KerberosView*>(lv_event_get_user_data(e));
    if (!self || !self->m_taTotpLabel || !self->m_taTotpSecret) return;
    const char* lbl = lv_textarea_get_text(self->m_taTotpLabel);
    const char* sec = lv_textarea_get_text(self->m_taTotpSecret);
    std::string errMsg;
    if (!security::TotpManager::instance().addEntry(lbl ? lbl : "", sec ? sec : "", &errMsg)) {
        UIManager::showToast(errMsg.empty() ? "Datos 2FA invalidos" : errMsg.c_str());
        return;
    }
    self->closeAddTotpModal();
    UIManager::showToast("Codigo 2FA guardado");
    self->updateUIState();
}

void KerberosView::typeTotpCb(lv_event_t* e) {
    auto* self = static_cast<KerberosView*>(lv_event_get_user_data(e));
    lv_obj_t* btn = (lv_obj_t*)lv_event_get_target(e);
    if (!self || !btn) return;
    size_t idx = (size_t)(uintptr_t)lv_obj_get_user_data(btn);
    if (idx >= self->m_cachedTotp.size()) return;

    time_t now = cbdos::time::getEpoch();
    if (now < kMinValidEpoch) {
        UIManager::showToast("Reloj sin sincronizar (ajusta Fecha y Hora)");
        return;
    }
    if (cbdos::usb::UsbManager::getInstance().getBootMode() != cbdos::usb::UsbMode::Hid ||
        !cbdos::hid::isConnected()) {
        UIManager::showToast("Conecta USB-OTG en modo HID");
        return;
    }

    uint32_t code = 0;
    const auto& entry = self->m_cachedTotp[idx];
    if (security::TotpManager::computeTotp6(entry.secret, entry.secretLen, (uint64_t)now, &code)) {
        char buf[8];
        snprintf(buf, sizeof(buf), "%06lu", (unsigned long)code);
        cbdos::hid::sendString(buf, 8);
        UIManager::showToast("Codigo 2FA enviado por USB");
    }
}

void KerberosView::deleteTotpCb(lv_event_t* e) {
    auto* self = static_cast<KerberosView*>(lv_event_get_user_data(e));
    lv_obj_t* btn = (lv_obj_t*)lv_event_get_target(e);
    if (!self || !btn) return;
    size_t idx = (size_t)(uintptr_t)lv_obj_get_user_data(btn);
    if (idx >= self->m_cachedTotp.size()) return;
    if (security::TotpManager::instance().deleteEntry(self->m_cachedTotp[idx].slotId)) {
        UIManager::showToast("Codigo 2FA eliminado");
        self->updateUIState();
    }
}

void KerberosView::savePinCb(lv_event_t* e) {
    auto* self = static_cast<KerberosView*>(lv_event_get_user_data(e));
    if (!self || !self->m_taPin) return;
    const char* txt = lv_textarea_get_text(self->m_taPin);
    if (!txt || strlen(txt) < 4) {
        UIManager::showToast("El PIN debe tener al menos 4 caracteres");
        return;
    }
    if (security::KerberosManager::instance().setOrChangePin(txt)) {
        lv_textarea_set_text(self->m_taPin, "");
        UIManager::closeKeyboard();
        UIManager::showToast("PIN FIDO2 actualizado");
        self->refreshPinUi();
    } else {
        UIManager::showToast("Error guardando PIN");
    }
}

void KerberosView::clearPinCb(lv_event_t* e) {
    auto* self = static_cast<KerberosView*>(lv_event_get_user_data(e));
    if (!self) return;
    if (!security::KerberosManager::instance().isPinSet()) {
        UIManager::showToast("No hay PIN configurado");
        return;
    }
    if (!self->m_confirmClearPin) {
        self->m_confirmClearPin = true;
        self->m_confirmClearPinMs = cbdos::system::getTimeMs();
        if (self->m_btnClearPin && lv_obj_is_valid(self->m_btnClearPin)) {
            lv_obj_set_style_bg_color(self->m_btnClearPin, lv_color_hex(0xEF4444), 0);
        }
        if (self->m_lblClearPin && lv_obj_is_valid(self->m_lblClearPin)) {
            lv_label_set_text(self->m_lblClearPin, "Confirmar?");
        }
        return;
    }
    self->resetPinClearConfirm();
    security::KerberosManager::instance().clearPin();
    UIManager::showToast("PIN FIDO2 eliminado");
    self->refreshPinUi();
}

} // namespace ui
} // namespace cbdos
