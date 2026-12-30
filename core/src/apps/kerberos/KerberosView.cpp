#include "KerberosView.hpp"
#include "../../ui/themes/DefaultTheme.h"
#include "../../ui/UIManager.hpp"
#include "../../ui/modals/UsbModal.hpp"
#include "../../ui/components/HeaderBar.hpp"
#include "cbdos/hid.hpp"
#include "cbdos/system.hpp"
#include "cbdos/usb_manager.hpp"
#include <cstdio>

namespace cbdos {
namespace ui {

namespace {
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
    lv_obj_set_style_pad_all(m_container, 10, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_container, 10, 0);
    DefaultTheme::disableScroll(m_container);

    security::KerberosManager::instance().init();
    auto usbMode = cbdos::usb::UsbManager::getInstance().getBootMode();
    if (usbMode == cbdos::usb::UsbMode::Fido || usbMode == cbdos::usb::UsbMode::Hid) {
        cbdos::hid::enable();
    } else {
        UIManager::showToast("Activa modo HID o FIDO2 en Modo USB");
    }

    buildMainLayout(m_container);
    m_lastAccountsRev = 0;
    m_lastPktCount = UINT32_MAX;
    m_lastCtr = UINT32_MAX;
    updateUIState();

    return true;
}

void KerberosView::onDestroy() {
    m_statusCard = nullptr;
    m_lblUsbBadge = nullptr;
    m_lblUsbStatus = nullptr;
    m_lblCounter = nullptr;
    m_btnMode = nullptr;
    m_accountsCard = nullptr;
    m_accountsList = nullptr;
    m_btnWipe = nullptr;
    m_lblWipe = nullptr;
    m_cachedAccounts.clear();
    BaseView::onDestroy();
}

void KerberosView::onShow() {
    BaseView::onShow();
    UIManager::getInstance().getHeaderBar().setTitle("Kerberos FIDO2");
    UIManager::getInstance().getHeaderBar().showWifi(false);
    updateUIState();
}

void KerberosView::onHide() {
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

void KerberosView::buildMainLayout(lv_obj_t* parent) {
    buildStatusCard(parent);
    buildAccountsCard(parent);
}

void KerberosView::buildStatusCard(lv_obj_t* parent) {
    m_statusCard = lv_obj_create(parent);
    lv_obj_set_size(m_statusCard, LV_PCT(100), LV_SIZE_CONTENT);
    DefaultTheme::applySunkenCard(m_statusCard, 12);
    lv_obj_set_style_pad_all(m_statusCard, 10, 0);
    lv_obj_set_flex_flow(m_statusCard, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_statusCard, 6, 0);
    DefaultTheme::disableScroll(m_statusCard);

    lv_obj_t* rowHeader = lv_obj_create(m_statusCard);
    lv_obj_set_size(rowHeader, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(rowHeader, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(rowHeader, 0, 0);
    lv_obj_set_style_pad_all(rowHeader, 0, 0);
    lv_obj_set_flex_flow(rowHeader, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(rowHeader, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(rowHeader);

    lv_obj_t* lblTitle = lv_label_create(rowHeader);
    lv_label_set_text(lblTitle, LV_SYMBOL_USB " KERBEROS FIDO2");
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblTitle, lv_color_hex(0x00E5FF), 0);

    m_lblUsbBadge = lv_label_create(rowHeader);
    lv_label_set_text(m_lblUsbBadge, "LISTO");
    lv_obj_set_style_text_font(m_lblUsbBadge, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblUsbBadge, lv_color_hex(0x94A3B8), 0);

    lv_obj_t* statusRow = lv_obj_create(m_statusCard);
    lv_obj_set_size(statusRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(statusRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(statusRow, 0, 0);
    lv_obj_set_style_pad_all(statusRow, 0, 0);
    lv_obj_set_flex_flow(statusRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(statusRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(statusRow);

    m_lblUsbStatus = lv_label_create(statusRow);
    lv_label_set_text(m_lblUsbStatus, "Esperando navegador WebAuthn...");
    lv_obj_set_flex_grow(m_lblUsbStatus, 1);
    lv_obj_set_style_text_font(m_lblUsbStatus, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblUsbStatus, lv_color_hex(0xFBBF24), 0);

    auto usbMode = cbdos::usb::UsbManager::getInstance().getBootMode();
    if (usbMode != cbdos::usb::UsbMode::Fido && usbMode != cbdos::usb::UsbMode::Hid) {
        m_btnMode = lv_button_create(statusRow);
        DefaultTheme::applyButton(m_btnMode, 8);
        lv_obj_set_style_pad_hor(m_btnMode, 10, 0);
        lv_obj_set_style_pad_ver(m_btnMode, 4, 0);
        lv_obj_t* bl = lv_label_create(m_btnMode);
        lv_label_set_text(bl, "Modo USB");
        lv_obj_set_style_text_font(bl, &lv_font_montserrat_12, 0);
        lv_obj_center(bl);
        lv_obj_add_event_cb(m_btnMode, openUsbModalCb, LV_EVENT_CLICKED, this);
    }

    m_lblCounter = lv_label_create(m_statusCard);
    lv_label_set_text(m_lblCounter, "Cuentas: 0 | Firmas NVS: 0");
    lv_obj_set_style_text_font(m_lblCounter, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblCounter, lv_color_hex(0x94A3B8), 0);
}

void KerberosView::buildAccountsCard(lv_obj_t* parent) {
    m_accountsCard = lv_obj_create(parent);
    lv_obj_set_size(m_accountsCard, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_grow(m_accountsCard, 1);
    DefaultTheme::applySunkenCard(m_accountsCard, 12);
    lv_obj_set_style_pad_all(m_accountsCard, 10, 0);
    lv_obj_set_flex_flow(m_accountsCard, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_accountsCard, 8, 0);
    DefaultTheme::disableScroll(m_accountsCard);

    lv_obj_t* header = lv_obj_create(m_accountsCard);
    lv_obj_set_size(header, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(header);

    lv_obj_t* lblTitle = lv_label_create(header);
    lv_label_set_text(lblTitle, "Cuentas Registradas");
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblTitle, lv_color_hex(0xFFFFFF), 0);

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

    m_accountsList = lv_obj_create(m_accountsCard);
    lv_obj_set_size(m_accountsList, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_grow(m_accountsList, 1);
    lv_obj_set_style_bg_opa(m_accountsList, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_accountsList, 0, 0);
    lv_obj_set_style_pad_all(m_accountsList, 0, 0);
    lv_obj_set_flex_flow(m_accountsList, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_accountsList, 6, 0);
    lv_obj_set_scroll_dir(m_accountsList, LV_DIR_VER);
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

        // Linea 1: Usuario + tipo ([Passkey] o [WebAuthn])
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

        // Linea 2: Sitio + usos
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

        // Boton eliminar / revocar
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

void KerberosView::resetWipeConfirm() {
    m_confirmWipe = false;
    if (m_btnWipe && lv_obj_is_valid(m_btnWipe)) {
        lv_obj_set_style_bg_color(m_btnWipe, lv_color_hex(0x334155), 0);
    }
    if (m_lblWipe && lv_obj_is_valid(m_lblWipe)) {
        lv_label_set_text(m_lblWipe, "Borrar Todo");
    }
}

void KerberosView::updateUIState() {
    auto& mgr = security::KerberosManager::instance();
    uint32_t pkts = mgr.getPacketsReceivedCount();
    uint32_t ctr = mgr.getSignatureCounter();
    uint32_t rev = mgr.getAccountsRevision();

    // Auto-reset de confirmacion de Borrar Todo tras 4s
    if (m_confirmWipe && (cbdos::system::getTimeMs() - m_confirmWipeMs > 4000)) {
        resetWipeConfirm();
    }

    bool accountsChanged = (rev != m_lastAccountsRev);
    if (accountsChanged) {
        m_lastAccountsRev = rev;
        rebuildAccountsList();
    }

    if (m_lblUsbStatus && m_lblUsbBadge && pkts != m_lastPktCount) {
        m_lastPktCount = pkts;
        auto usbMode = cbdos::usb::UsbManager::getInstance().getBootMode();
        if (usbMode != cbdos::usb::UsbMode::Fido && usbMode != cbdos::usb::UsbMode::Hid) {
            char buf[64];
            snprintf(buf, sizeof(buf), "Modo %s: pulsa Modo USB", usbModeName(usbMode));
            lv_label_set_text(m_lblUsbStatus, buf);
            lv_obj_set_style_text_color(m_lblUsbStatus, lv_color_hex(0xEF4444), 0);
            lv_label_set_text(m_lblUsbBadge, "MODO USB");
            lv_obj_set_style_text_color(m_lblUsbBadge, lv_color_hex(0xEF4444), 0);
        } else if (pkts > 0) {
            char sbuf[64];
            snprintf(sbuf, sizeof(sbuf), "Conectado: %lu paquetes USB", (unsigned long)pkts);
            lv_label_set_text(m_lblUsbStatus, sbuf);
            lv_obj_set_style_text_color(m_lblUsbStatus, lv_color_hex(0x10B981), 0);
            lv_label_set_text(m_lblUsbBadge, "ACTIVO");
            lv_obj_set_style_text_color(m_lblUsbBadge, lv_color_hex(0x10B981), 0);
        } else {
            lv_label_set_text(m_lblUsbStatus, "Esperando navegador WebAuthn...");
            lv_obj_set_style_text_color(m_lblUsbStatus, lv_color_hex(0xFBBF24), 0);
            lv_label_set_text(m_lblUsbBadge, "LISTO");
            lv_obj_set_style_text_color(m_lblUsbBadge, lv_color_hex(0x94A3B8), 0);
        }
    }

    if (m_lblCounter && (ctr != m_lastCtr || accountsChanged)) {
        m_lastCtr = ctr;
        char cbuf[64];
        snprintf(cbuf, sizeof(cbuf), "Cuentas: %u | Firmas NVS: %lu",
                 (unsigned)m_cachedAccounts.size(),
                 (unsigned long)ctr);
        lv_label_set_text(m_lblCounter, cbuf);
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

} // namespace ui
} // namespace cbdos
