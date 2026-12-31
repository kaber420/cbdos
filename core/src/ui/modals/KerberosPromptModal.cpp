#include "KerberosPromptModal.hpp"
#include "SystemModalCoordinator.hpp"
#include "../UiMetrics.hpp"
#include "../themes/DefaultTheme.h"
#include "KerberosManager.hpp"
#include <cstdio>

namespace cbdos {
namespace ui {

lv_obj_t* KerberosPromptModal::s_modalMask = nullptr;
lv_obj_t* KerberosPromptModal::s_btnDeny = nullptr;
lv_obj_t* KerberosPromptModal::s_btnApprove = nullptr;
std::function<void()> KerberosPromptModal::s_onDone = nullptr;

void KerberosPromptModal::cleanupControlsFromGroup() {
    lv_group_t* grp = lv_group_get_default();
    if (grp) {
        if (s_btnDeny && lv_obj_is_valid(s_btnDeny)) {
            lv_group_remove_obj(s_btnDeny);
        }
        if (s_btnApprove && lv_obj_is_valid(s_btnApprove)) {
            lv_group_remove_obj(s_btnApprove);
        }
    }
    s_btnDeny = nullptr;
    s_btnApprove = nullptr;
}

void KerberosPromptModal::approve_cb(lv_event_t* e) {
    (void)e;
    security::KerberosManager::instance().approvePresence();
    hide();
}

void KerberosPromptModal::deny_cb(lv_event_t* e) {
    (void)e;
    security::KerberosManager::instance().denyPresence();
    hide();
}

void KerberosPromptModal::update() {
    bool pending = security::KerberosManager::instance().isPresencePending();
    bool active = (SystemModalCoordinator::getInstance().getActiveModalId() == MODAL_ID) ||
                  (s_modalMask && lv_obj_is_valid(s_modalMask));
    if (pending && !active) {
        show();
    } else if (!pending && active) {
        hide();
    }
}

void KerberosPromptModal::hide() {
    cleanupControlsFromGroup();

    auto done = std::move(s_onDone);
    s_onDone = nullptr;
    s_modalMask = nullptr;

    if (done) {
        done();
    } else {
        SystemModalCoordinator::getInstance().cancel(MODAL_ID);
    }
}

void KerberosPromptModal::show() {
    SystemModalRequest req;
    req.id = MODAL_ID;
    req.priority = ModalPriority::Critical;
    req.builder = [](lv_obj_t* layerTop, std::function<void()> onDone) -> lv_obj_t* {
        const auto& mgr = security::KerberosManager::instance();
        const auto reqData = mgr.getPresenceRequest();
        const auto metrics = UiMetrics::current();

        s_onDone = std::move(onDone);

        lv_obj_t* mask = lv_obj_create(layerTop);
        lv_obj_set_size(mask, LV_PCT(100), LV_PCT(100));
        lv_obj_set_pos(mask, 0, 0);
        lv_obj_set_style_bg_color(mask, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(mask, LV_OPA_80, 0);
        lv_obj_set_style_border_width(mask, 0, 0);
        lv_obj_set_style_pad_all(mask, 12, 0);
        lv_obj_remove_flag(mask, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t* card = lv_obj_create(mask);
        applyAdaptiveModalSize(card, metrics, 420, 320);
        DefaultTheme::applyRaisedCard(card, 16);
        lv_obj_set_style_border_color(card, reqData.isRegistration ? lv_color_hex(0x00E5FF) : lv_color_hex(0xFBBF24), 0);
        lv_obj_set_style_border_width(card, 2, 0);
        lv_obj_center(card);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_all(card, 16, 0);
        lv_obj_set_style_pad_row(card, 10, 0);
        lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);

        // Titulo
        lv_obj_t* title = lv_label_create(card);
        lv_label_set_text(title, reqData.isRegistration
            ? (LV_SYMBOL_PLUS " NUEVO REGISTRO FIDO2")
            : (LV_SYMBOL_OK " INICIO DE SESION FIDO2"));
        lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(title, reqData.isRegistration ? lv_color_hex(0x00E5FF) : lv_color_hex(0xFBBF24), 0);

        // Tarjeta interior con sitio y cuenta reales
        lv_obj_t* infoBox = lv_obj_create(card);
        lv_obj_set_size(infoBox, LV_PCT(100), LV_SIZE_CONTENT);
        DefaultTheme::applySunkenCard(infoBox, 10);
        lv_obj_set_style_pad_all(infoBox, 12, 0);
        lv_obj_set_flex_flow(infoBox, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(infoBox, 6, 0);
        DefaultTheme::disableScroll(infoBox);

        char siteBuf[96];
        snprintf(siteBuf, sizeof(siteBuf), "Sitio: %s",
                 reqData.rpId.empty() ? "Sitio WebAuthn" : reqData.rpId.c_str());
        lv_obj_t* lblSite = lv_label_create(infoBox);
        lv_label_set_text(lblSite, siteBuf);
        lv_obj_set_width(lblSite, LV_PCT(100));
        lv_label_set_long_mode(lblSite, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_font(lblSite, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lblSite, lv_color_hex(0xFFFFFF), 0);

        char userBuf[96];
        snprintf(userBuf, sizeof(userBuf), "Cuenta: %s",
                 reqData.userName.empty() ? "(Passkey / Sin usuario)" : reqData.userName.c_str());
        lv_obj_t* lblUser = lv_label_create(infoBox);
        lv_label_set_text(lblUser, userBuf);
        lv_obj_set_width(lblUser, LV_PCT(100));
        lv_label_set_long_mode(lblUser, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_font(lblUser, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lblUser, lv_color_hex(0x94A3B8), 0);

        // Pregunta
        lv_obj_t* lblQ = lv_label_create(card);
        lv_label_set_text(lblQ, reqData.isRegistration
            ? "Guardar y registrar esta cuenta?"
            : "Autorizar acceso con tu llave?");
        lv_obj_set_style_text_font(lblQ, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblQ, lv_color_hex(0xCBD5E1), 0);

        // Botones Rechazar / Aprobar
        lv_obj_t* btnRow = lv_obj_create(card);
        lv_obj_set_size(btnRow, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(btnRow, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(btnRow, 0, 0);
        lv_obj_set_style_pad_all(btnRow, 0, 0);
        lv_obj_set_flex_flow(btnRow, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_pad_column(btnRow, 12, 0);
        DefaultTheme::disableScroll(btnRow);

        lv_obj_t* btnDeny = lv_button_create(btnRow);
        lv_obj_set_flex_grow(btnDeny, 1);
        lv_obj_set_height(btnDeny, 46);
        lv_obj_set_style_bg_color(btnDeny, lv_color_hex(0xEF4444), 0);
        lv_obj_set_style_radius(btnDeny, 10, 0);
        lv_obj_add_event_cb(btnDeny, deny_cb, LV_EVENT_CLICKED, nullptr);

        lv_obj_t* lblDeny = lv_label_create(btnDeny);
        lv_label_set_text(lblDeny, LV_SYMBOL_CLOSE " Rechazar");
        lv_obj_set_style_text_font(lblDeny, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lblDeny, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(lblDeny);

        lv_obj_t* btnApprove = lv_button_create(btnRow);
        lv_obj_set_flex_grow(btnApprove, 1);
        lv_obj_set_height(btnApprove, 46);
        lv_obj_set_style_bg_color(btnApprove, lv_color_hex(0x10B981), 0);
        lv_obj_set_style_radius(btnApprove, 10, 0);
        lv_obj_add_event_cb(btnApprove, approve_cb, LV_EVENT_CLICKED, nullptr);

        lv_obj_t* lblApprove = lv_label_create(btnApprove);
        lv_label_set_text(lblApprove, LV_SYMBOL_OK " Aprobar");
        lv_obj_set_style_text_font(lblApprove, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lblApprove, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(lblApprove);

        s_modalMask = mask;
        s_btnDeny = btnDeny;
        s_btnApprove = btnApprove;

        lv_group_t* grp = lv_group_get_default();
        if (grp) {
            lv_group_add_obj(grp, btnDeny);
            lv_group_add_obj(grp, btnApprove);
            lv_group_focus_obj(btnApprove);
        }

        return mask;
    };
    req.onDismissed = []() {
        cleanupControlsFromGroup();
        s_modalMask = nullptr;
        s_onDone = nullptr;
    };

    SystemModalCoordinator::getInstance().enqueue(std::move(req));
}

}  // namespace ui
}  // namespace cbdos
