#include "../RestProberView.hpp"
#include "RestProberCommon.hpp"
#include "../../UIManager.hpp"
#include "../../themes/DefaultTheme.h"
#include "../../../network/RestProberService.hpp"

#include <algorithm>
#include <strings.h>

namespace cbdos {
namespace ui {

void RestProberView::setupAdvancedTab(lv_obj_t* pane) {
    using namespace restprober;

    lv_obj_set_flex_flow(pane, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(pane, 0, 0);
    lv_obj_set_style_pad_gap(pane, 6, 0);
    DefaultTheme::disableScroll(pane);

    // Sub-barra: Headers | Body | Auth/TLS
    lv_obj_t* subBar = lv_obj_create(pane);
    lv_obj_set_size(subBar, LV_PCT(100), 32);
    lv_obj_set_flex_flow(subBar, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(subBar, 0, 0);
    lv_obj_set_style_pad_gap(subBar, 6, 0);
    lv_obj_set_style_bg_opa(subBar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(subBar, 0, 0);
    DefaultTheme::disableScroll(subBar);

    static const char* kSubNames[3] = {"Headers", "Body", "Auth/TLS"};
    for (int i = 0; i < 3; ++i) {
        lv_obj_t* btn = lv_button_create(subBar);
        lv_obj_set_height(btn, 30);
        lv_obj_set_flex_grow(btn, 1);
        DefaultTheme::applyButton(btn, 6);
        lv_obj_set_user_data(btn, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
        lv_obj_add_event_cb(btn, [](lv_event_t* e) {
            auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
            lv_obj_t* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
            if (!self || !target) return;
            int idx = static_cast<int>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target)));
            self->switchAdvSubTab(idx);
        }, LV_EVENT_CLICKED, this);

        lv_obj_t* lbl = lv_label_create(btn);
        lv_label_set_text(lbl, kSubNames[i]);
        lv_obj_center(lbl);
        m_advTabBtns[i] = btn;
    }

    // Contenedor de sub-paneles
    lv_obj_t* body = lv_obj_create(pane);
    lv_obj_set_size(body, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_style_pad_all(body, 0, 0);
    lv_obj_set_style_bg_opa(body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(body, 0, 0);
    DefaultTheme::disableScroll(body);

    m_advHeadersPane = lv_obj_create(body);
    lv_obj_set_size(m_advHeadersPane, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_advHeadersPane, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_advHeadersPane, 0, 0);
    lv_obj_set_style_pad_all(m_advHeadersPane, 0, 0);

    m_advBodyPane = lv_obj_create(body);
    lv_obj_set_size(m_advBodyPane, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_advBodyPane, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_advBodyPane, 0, 0);
    lv_obj_set_style_pad_all(m_advBodyPane, 0, 0);

    m_advOptionsPane = lv_obj_create(body);
    lv_obj_set_size(m_advOptionsPane, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_advOptionsPane, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_advOptionsPane, 0, 0);
    lv_obj_set_style_pad_all(m_advOptionsPane, 0, 0);

    setupHeadersSubPane(m_advHeadersPane);
    setupBodySubPane(m_advBodyPane);
    setupOptionsSubPane(m_advOptionsPane);

    switchAdvSubTab(0);
}

void RestProberView::switchAdvSubTab(int index) {
    using namespace restprober;
    UIManager::closeKeyboard();
    m_activeAdvTab = index;

    setHidden(m_advHeadersPane, index != 0);
    setHidden(m_advBodyPane, index != 1);
    setHidden(m_advOptionsPane, index != 2);

    for (int i = 0; i < 3; ++i) {
        if (!m_advTabBtns[i]) continue;
        lv_obj_set_style_border_color(m_advTabBtns[i],
                                      lv_color_hex(i == index ? kColAccent : kColBorder), 0);
    }
}

void RestProberView::setupHeadersSubPane(lv_obj_t* pane) {
    using namespace restprober;

    lv_obj_set_flex_flow(pane, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(pane, 0, 0);
    lv_obj_set_style_pad_gap(pane, 6, 0);
    DefaultTheme::disableScroll(pane);

    lv_obj_t* actRow = lv_obj_create(pane);
    lv_obj_set_size(actRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(actRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(actRow, 0, 0);
    lv_obj_set_style_pad_gap(actRow, 5, 0);
    lv_obj_set_style_bg_opa(actRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(actRow, 0, 0);
    DefaultTheme::disableScroll(actRow);

    auto makeBtn = [&](const char* txt, uint32_t col, lv_event_cb_t cb) {
        lv_obj_t* b = lv_button_create(actRow);
        lv_obj_set_height(b, 30);
        lv_obj_set_flex_grow(b, 1);
        DefaultTheme::applyButton(b, 6);
        lv_obj_set_style_border_color(b, lv_color_hex(col), 0);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, this);
        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, txt);
        lv_obj_set_style_text_color(l, lv_color_hex(col), 0);
        lv_obj_center(l);
    };

    makeBtn(LV_SYMBOL_PLUS " Header", kColAccent, addHeaderBtnCb);
    makeBtn("+ Bearer", kColBlue, [](lv_event_t* e) {
        auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (view) view->upsertHeader("Authorization", "Bearer {{token}}");
    });
    makeBtn("+ JSON", kColGreen, [](lv_event_t* e) {
        auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (view) view->upsertHeader("Content-Type", "application/json");
    });
    makeBtn(LV_SYMBOL_TRASH, kColRed, clearHeadersBtnCb);

    m_headersListCont = lv_obj_create(pane);
    lv_obj_set_size(m_headersListCont, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_grow(m_headersListCont, 1);
    lv_obj_set_flex_flow(m_headersListCont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_headersListCont, 6, 0);
    lv_obj_set_style_pad_gap(m_headersListCont, 6, 0);
    DefaultTheme::applySunkenCard(m_headersListCont, 8);
    lv_obj_add_flag(m_headersListCont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(m_headersListCont, LV_DIR_VER);

    // Cabecera por defecto para agilizar APIs REST
    addHeaderRow("Content-Type", "application/json");
}

void RestProberView::setupOptionsSubPane(lv_obj_t* pane) {
    using namespace restprober;

    lv_obj_set_flex_flow(pane, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(pane, 0, 0);
    lv_obj_set_style_pad_gap(pane, 8, 0);
    lv_obj_add_flag(pane, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(pane, LV_DIR_VER);

    // Tarjeta 1: Basic Auth
    lv_obj_t* authCard = lv_obj_create(pane);
    lv_obj_set_size(authCard, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(authCard, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(authCard, 8, 0);
    lv_obj_set_style_pad_gap(authCard, 6, 0);
    DefaultTheme::applyRaisedCard(authCard, 8);

    lv_obj_t* lblAuth = lv_label_create(authCard);
    lv_label_set_text(lblAuth, "Basic Auth (genera cabecera Authorization)");
    lv_obj_set_style_text_color(lblAuth, lv_color_hex(kColAccent), 0);

    m_taAuthUser = lv_textarea_create(authCard);
    lv_textarea_set_one_line(m_taAuthUser, true);
    lv_obj_set_size(m_taAuthUser, LV_PCT(100), 36);
    lv_textarea_set_placeholder_text(m_taAuthUser, "Usuario");
    DefaultTheme::applyTextArea(m_taAuthUser, 6);
    UIManager::attachKeyboard(m_taAuthUser);

    m_taAuthPass = lv_textarea_create(authCard);
    lv_textarea_set_one_line(m_taAuthPass, true);
    lv_textarea_set_password_mode(m_taAuthPass, true);
    lv_obj_set_size(m_taAuthPass, LV_PCT(100), 36);
    lv_textarea_set_placeholder_text(m_taAuthPass, "Clave / Password");
    DefaultTheme::applyTextArea(m_taAuthPass, 6);
    UIManager::attachKeyboard(m_taAuthPass);

    lv_obj_t* btnApplyAuth = lv_button_create(authCard);
    lv_obj_set_size(btnApplyAuth, LV_PCT(100), 34);
    DefaultTheme::applyButton(btnApplyAuth, 6);
    lv_obj_set_style_border_color(btnApplyAuth, lv_color_hex(kColAccent), 0);
    lv_obj_t* lblApply = lv_label_create(btnApplyAuth);
    lv_label_set_text(lblApply, "Aplicar Basic Auth");
    lv_obj_set_style_text_color(lblApply, lv_color_hex(kColAccent), 0);
    lv_obj_center(lblApply);
    lv_obj_add_event_cb(btnApplyAuth, [](lv_event_t* e) {
        auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (!self || !self->m_taAuthUser || !self->m_taAuthPass) return;
        std::string user = lv_textarea_get_text(self->m_taAuthUser);
        std::string pass = lv_textarea_get_text(self->m_taAuthPass);
        if (user.empty()) {
            UIManager::showToast("Ingresa un usuario");
            return;
        }
        std::string b64 = cbdos::network::RestProberService::encodeBase64(user + ":" + pass);
        self->upsertHeader("Authorization", "Basic " + b64);
        UIManager::showToast("Basic Auth aplicado a Headers");
    }, LV_EVENT_CLICKED, this);

    // Tarjeta 2: Timeout & TLS
    lv_obj_t* optCard = lv_obj_create(pane);
    lv_obj_set_size(optCard, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(optCard, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(optCard, 8, 0);
    lv_obj_set_style_pad_gap(optCard, 8, 0);
    DefaultTheme::applyRaisedCard(optCard, 8);

    lv_obj_t* lblTimeout = lv_label_create(optCard);
    lv_label_set_text(lblTimeout, "Timeout de peticion");
    lv_obj_set_style_text_color(lblTimeout, lv_color_hex(kColTextMuted), 0);

    lv_obj_t* tRow = lv_obj_create(optCard);
    lv_obj_set_size(tRow, LV_PCT(100), 32);
    lv_obj_set_flex_flow(tRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(tRow, 0, 0);
    lv_obj_set_style_pad_gap(tRow, 6, 0);
    lv_obj_set_style_bg_opa(tRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(tRow, 0, 0);
    DefaultTheme::disableScroll(tRow);

    static const uint32_t kTimeouts[4] = {5000, 8000, 15000, 30000};
    static const char* kTimeoutLabels[4] = {"5s", "8s", "15s", "30s"};
    for (int i = 0; i < 4; ++i) {
        lv_obj_t* b = lv_button_create(tRow);
        lv_obj_set_height(b, 30);
        lv_obj_set_flex_grow(b, 1);
        DefaultTheme::applyButton(b, 6);
        lv_obj_set_user_data(b, reinterpret_cast<void*>(static_cast<uintptr_t>(kTimeouts[i])));
        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, kTimeoutLabels[i]);
        lv_obj_center(l);
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
            lv_obj_t* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
            if (!self || !target) return;
            self->m_timeoutMs = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target)));
            self->updateTimeoutButtons();
        }, LV_EVENT_CLICKED, this);
        m_timeoutBtns[i] = b;
    }
    updateTimeoutButtons();

    // Switch TLS Insecure
    lv_obj_t* tlsRow = lv_obj_create(optCard);
    lv_obj_set_size(tlsRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(tlsRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(tlsRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(tlsRow, 0, 0);
    lv_obj_set_style_bg_opa(tlsRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(tlsRow, 0, 0);
    DefaultTheme::disableScroll(tlsRow);

    lv_obj_t* lblTls = lv_label_create(tlsRow);
    lv_label_set_text(lblTls, "TLS Insecure (autofirmados)");
    lv_obj_set_style_text_color(lblTls, lv_color_hex(kColText), 0);

    m_swTlsInsecure = lv_switch_create(tlsRow);
    if (m_tlsInsecure) lv_obj_add_state(m_swTlsInsecure, LV_STATE_CHECKED);
    lv_obj_add_event_cb(m_swTlsInsecure, [](lv_event_t* e) {
        auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
        lv_obj_t* sw = static_cast<lv_obj_t*>(lv_event_get_target(e));
        if (!self || !sw) return;
        self->m_tlsInsecure = lv_obj_has_state(sw, LV_STATE_CHECKED);
    }, LV_EVENT_VALUE_CHANGED, this);
}

void RestProberView::updateTimeoutButtons() {
    using namespace restprober;
    static const uint32_t kTimeouts[4] = {5000, 8000, 15000, 30000};
    for (int i = 0; i < 4; ++i) {
        if (!m_timeoutBtns[i]) continue;
        bool active = (m_timeoutMs == kTimeouts[i]);
        lv_obj_set_style_border_color(m_timeoutBtns[i],
                                      lv_color_hex(active ? kColAccent : kColBorder), 0);
    }
}

void RestProberView::addHeaderRow(const std::string& key, const std::string& val) {
    if (!m_headersListCont) return;
    using namespace restprober;

    HeaderRowWidget row;
    row.rowObj = lv_obj_create(m_headersListCont);
    lv_obj_set_size(row.rowObj, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row.rowObj, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row.rowObj, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(row.rowObj, 2, 0);
    lv_obj_set_style_pad_gap(row.rowObj, 5, 0);
    lv_obj_set_style_bg_opa(row.rowObj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row.rowObj, 0, 0);
    DefaultTheme::disableScroll(row.rowObj);

    row.taKey = lv_textarea_create(row.rowObj);
    lv_textarea_set_one_line(row.taKey, true);
    lv_obj_set_height(row.taKey, 34);
    lv_obj_set_flex_grow(row.taKey, 1);
    lv_textarea_set_placeholder_text(row.taKey, "Clave");
    if (!key.empty()) lv_textarea_set_text(row.taKey, key.c_str());
    DefaultTheme::applyTextArea(row.taKey, 6);
    UIManager::attachKeyboard(row.taKey);

    row.taVal = lv_textarea_create(row.rowObj);
    lv_textarea_set_one_line(row.taVal, true);
    lv_obj_set_height(row.taVal, 34);
    lv_obj_set_flex_grow(row.taVal, 1);
    lv_textarea_set_placeholder_text(row.taVal, "Valor");
    if (!val.empty()) lv_textarea_set_text(row.taVal, val.c_str());
    DefaultTheme::applyTextArea(row.taVal, 6);
    UIManager::attachKeyboard(row.taVal);

    lv_obj_t* btnDel = lv_button_create(row.rowObj);
    lv_obj_set_size(btnDel, 30, 32);
    DefaultTheme::applyButton(btnDel, 6);
    lv_obj_set_style_border_color(btnDel, lv_color_hex(kColRed), 0);
    lv_obj_set_user_data(btnDel, row.rowObj);
    lv_obj_add_event_cb(btnDel, [](lv_event_t* e) {
        auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
        lv_obj_t* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
        if (!view || !btn) return;
        lv_obj_t* parentRow = static_cast<lv_obj_t*>(lv_obj_get_user_data(btn));
        // Purgar del vector m_headerRows antes de eliminar el widget LVGL
        view->m_headerRows.erase(
            std::remove_if(view->m_headerRows.begin(), view->m_headerRows.end(),
                           [parentRow](const HeaderRowWidget& w) { return w.rowObj == parentRow; }),
            view->m_headerRows.end());
        if (parentRow && lv_obj_is_valid(parentRow)) {
            lv_obj_delete(parentRow);
        }
        view->updateTabLabels();
    }, LV_EVENT_CLICKED, this);

    lv_obj_t* lblDel = lv_label_create(btnDel);
    lv_label_set_text(lblDel, LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_color(lblDel, lv_color_hex(kColRed), 0);
    lv_obj_center(lblDel);

    m_headerRows.push_back(row);
    updateTabLabels();
}

void RestProberView::upsertHeader(const std::string& key, const std::string& val) {
    for (auto& r : m_headerRows) {
        if (!r.taKey || !lv_obj_is_valid(r.taKey) || !r.taVal || !lv_obj_is_valid(r.taVal)) continue;
        if (strcasecmp(lv_textarea_get_text(r.taKey), key.c_str()) == 0) {
            lv_textarea_set_text(r.taVal, val.c_str());
            updateTabLabels();
            return;
        }
    }
    addHeaderRow(key, val);
}

void RestProberView::clearHeaders() {
    if (m_headersListCont && lv_obj_is_valid(m_headersListCont)) {
        lv_obj_clean(m_headersListCont);
    }
    m_headerRows.clear();
    updateTabLabels();
}

void RestProberView::addHeaderBtnCb(lv_event_t* e) {
    auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
    if (view) view->addHeaderRow();
}

void RestProberView::clearHeadersBtnCb(lv_event_t* e) {
    auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
    if (view) view->clearHeaders();
}

} // namespace ui
} // namespace cbdos
