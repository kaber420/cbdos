#include "PermissionPromptModal.hpp"
#include "SystemModalCoordinator.hpp"
#include "../UiMetrics.hpp"
#include "../themes/DefaultTheme.h"
#include "cbdos/language.hpp"
#include <cstdio>
#include <memory>

namespace cbdos {
namespace ui {

using cbdos::permissions::AppRule;
using cbdos::permissions::CallerOrigin;
using cbdos::permissions::Capability;
using cbdos::permissions::GrantResult;
using cbdos::permissions::PermissionManager;
using cbdos::permissions::PermissionRequest;

namespace {

const char* capabilitySymbol(Capability cap) {
    switch (cap) {
        case Capability::Camera:     return LV_SYMBOL_EYE_OPEN;
        case Capability::Microphone: return LV_SYMBOL_AUDIO;
        case Capability::Hid:        return LV_SYMBOL_KEYBOARD;
        case Capability::Network:    return LV_SYMBOL_WIFI;
        case Capability::Jp1:        return LV_SYMBOL_USB;
        default:                     return LV_SYMBOL_WARNING;
    }
}

uint32_t capabilityColor(Capability cap) {
    switch (cap) {
        case Capability::Camera:     return 0xEF4444;
        case Capability::Microphone: return 0xF97316;
        case Capability::Hid:        return 0xFBBF24;
        case Capability::Network:    return 0x38BDF8;
        case Capability::Jp1:        return 0xA78BFA;
        default:                     return 0x94A3B8;
    }
}

struct OriginBadgeInfo {
    const char* label;
    uint32_t bgColor;
};

OriginBadgeInfo originBadge(CallerOrigin origin, bool isEn) {
    switch (origin) {
        case CallerOrigin::SystemNative:
            return { isEn ? "Native" : "Nativa", 0x065F46 };
        case CallerOrigin::LuaScript:
            return { isEn ? "Lua Script" : "Script Lua", 0x92400E };
        case CallerOrigin::External:
        default:
            return { isEn ? "External" : "Externo", 0x7F1D1D };
    }
}

struct PromptCtx {
    PermissionRequest req;
    bool allowRemember = false;
    bool resolved = false;
    std::function<void(GrantResult)> onResult;
    std::function<void()> onDone;
    lv_obj_t* btnDeny = nullptr;
    lv_obj_t* btnOnce = nullptr;
    lv_obj_t* btnAlways = nullptr;

    void cleanupGroup() {
        lv_group_t* grp = lv_group_get_default();
        if (grp) {
            if (btnDeny && lv_obj_is_valid(btnDeny)) lv_group_remove_obj(btnDeny);
            if (btnOnce && lv_obj_is_valid(btnOnce)) lv_group_remove_obj(btnOnce);
            if (btnAlways && lv_obj_is_valid(btnAlways)) lv_group_remove_obj(btnAlways);
        }
        btnDeny = nullptr;
        btnOnce = nullptr;
        btnAlways = nullptr;
    }

    void resolve(GrantResult res, bool persistAllow) {
        if (resolved) return;
        resolved = true;

        cleanupGroup();

        if (persistAllow && allowRemember && req.origin == CallerOrigin::SystemNative) {
            PermissionManager::getInstance().setAppRule(
                req.capability, req.appId, req.appName, AppRule::Allow);
        }

        auto cb = std::move(onResult);
        onResult = nullptr;
        auto done = std::move(onDone);
        onDone = nullptr;

        if (done) done();
        if (cb) cb(res);
    }

    void ensureResolvedOnDismiss() {
        cleanupGroup();
        if (!resolved) {
            resolved = true;
            auto cb = std::move(onResult);
            onResult = nullptr;
            onDone = nullptr;
            if (cb) cb(GrantResult::Denied);
        }
    }
};

struct BtnAction {
    std::shared_ptr<PromptCtx> ctx;
    GrantResult result;
    bool persistAllow;
};

static void actionBtnEventCb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    auto* action = static_cast<BtnAction*>(lv_event_get_user_data(e));
    if (!action) return;

    if (code == LV_EVENT_CLICKED) {
        if (action->ctx) {
            action->ctx->resolve(action->result, action->persistAllow);
        }
    } else if (code == LV_EVENT_DELETE) {
        delete action;
    }
}

} // namespace

void PermissionPromptModal::show(const PermissionRequest& req,
                                 bool allowRemember,
                                 std::function<void(GrantResult)> onResult) {
    auto ctx = std::make_shared<PromptCtx>();
    ctx->req = req;
    ctx->allowRemember = allowRemember && (req.origin == CallerOrigin::SystemNative);
    ctx->onResult = std::move(onResult);

    SystemModalRequest modalReq;
    modalReq.id = std::string("perm_") + req.appId + "_" + cbdos::permissions::capabilityKey(req.capability);
    modalReq.priority = ModalPriority::High;
    modalReq.builder = [ctx](lv_obj_t* layerTop, std::function<void()> onDone) -> lv_obj_t* {
        ctx->onDone = std::move(onDone);
        const bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
        const auto metrics = UiMetrics::current();
        const uint32_t accent = capabilityColor(ctx->req.capability);

        lv_obj_t* mask = lv_obj_create(layerTop);
        lv_obj_set_size(mask, LV_PCT(100), LV_PCT(100));
        lv_obj_set_pos(mask, 0, 0);
        lv_obj_set_style_bg_color(mask, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(mask, LV_OPA_80, 0);
        lv_obj_set_style_border_width(mask, 0, 0);
        lv_obj_set_style_pad_all(mask, 12, 0);
        lv_obj_remove_flag(mask, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t* card = lv_obj_create(mask);
        applyAdaptiveModalSize(card, metrics, 430, 340);
        DefaultTheme::applyRaisedCard(card, 16);
        lv_obj_set_style_border_color(card, lv_color_hex(accent), 0);
        lv_obj_set_style_border_width(card, 2, 0);
        lv_obj_center(card);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_all(card, 16, 0);
        lv_obj_set_style_pad_row(card, 10, 0);
        lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);

        // Título con icono y nombre de capacidad
        char titleBuf[96];
        snprintf(titleBuf, sizeof(titleBuf), "%s %s: %s",
                 capabilitySymbol(ctx->req.capability),
                 isEn ? "Permission" : "Permiso",
                 cbdos::permissions::capabilityName(ctx->req.capability, isEn));
        lv_obj_t* lblTitle = lv_label_create(card);
        lv_label_set_text(lblTitle, titleBuf);
        lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(lblTitle, lv_color_hex(accent), 0);

        // Fila appName + badge de origen
        lv_obj_t* appRow = lv_obj_create(card);
        lv_obj_set_size(appRow, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(appRow, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(appRow, 0, 0);
        lv_obj_set_style_pad_all(appRow, 0, 0);
        lv_obj_set_flex_flow(appRow, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_flex_align(appRow, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(appRow, 8, 0);
        lv_obj_set_style_pad_row(appRow, 4, 0);
        DefaultTheme::disableScroll(appRow);

        lv_obj_t* lblApp = lv_label_create(appRow);
        lv_label_set_text(lblApp, ctx->req.appName.empty() ? ctx->req.appId.c_str() : ctx->req.appName.c_str());
        lv_obj_set_style_text_font(lblApp, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lblApp, lv_color_hex(0xFFFFFF), 0);

        OriginBadgeInfo badge = originBadge(ctx->req.origin, isEn);
        lv_obj_t* pill = lv_obj_create(appRow);
        lv_obj_set_size(pill, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_color(pill, lv_color_hex(badge.bgColor), 0);
        lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(pill, 0, 0);
        lv_obj_set_style_radius(pill, 8, 0);
        lv_obj_set_style_pad_hor(pill, 8, 0);
        lv_obj_set_style_pad_ver(pill, 3, 0);
        DefaultTheme::disableScroll(pill);

        lv_obj_t* lblBadge = lv_label_create(pill);
        lv_label_set_text(lblBadge, badge.label);
        lv_obj_set_style_text_font(lblBadge, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblBadge, lv_color_hex(0xFFFFFF), 0);

        // Caja de detalles: motivo y alcance
        lv_obj_t* infoBox = lv_obj_create(card);
        lv_obj_set_size(infoBox, LV_PCT(100), LV_SIZE_CONTENT);
        DefaultTheme::applySunkenCard(infoBox, 10);
        lv_obj_set_style_pad_all(infoBox, 12, 0);
        lv_obj_set_flex_flow(infoBox, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(infoBox, 6, 0);
        DefaultTheme::disableScroll(infoBox);

        std::string purposeText = std::string(isEn ? "Reason: " : "Motivo: ") +
            (ctx->req.purpose.empty() ? (isEn ? "Not specified" : "No especificado") : ctx->req.purpose);
        lv_obj_t* lblPurpose = lv_label_create(infoBox);
        lv_label_set_text(lblPurpose, purposeText.c_str());
        lv_obj_set_width(lblPurpose, LV_PCT(100));
        lv_label_set_long_mode(lblPurpose, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_font(lblPurpose, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblPurpose, lv_color_hex(0xE2E8F0), 0);

        if (!ctx->req.scopeLabel.empty()) {
            std::string scopeText = std::string(isEn ? "Scope: " : "Alcance: ") + ctx->req.scopeLabel;
            lv_obj_t* lblScope = lv_label_create(infoBox);
            lv_label_set_text(lblScope, scopeText.c_str());
            lv_obj_set_width(lblScope, LV_PCT(100));
            lv_label_set_long_mode(lblScope, LV_LABEL_LONG_WRAP);
            lv_obj_set_style_text_font(lblScope, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(lblScope, lv_color_hex(0x94A3B8), 0);
        }

        // Botones de acción
        lv_obj_t* btnRow = lv_obj_create(card);
        lv_obj_set_size(btnRow, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(btnRow, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(btnRow, 0, 0);
        lv_obj_set_style_pad_all(btnRow, 0, 0);
        lv_obj_set_flex_flow(btnRow, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_flex_align(btnRow, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(btnRow, 8, 0);
        lv_obj_set_style_pad_row(btnRow, 8, 0);
        DefaultTheme::disableScroll(btnRow);

        auto makeBtn = [&](const char* text, uint32_t bgHex, GrantResult res, bool persist) -> lv_obj_t* {
            lv_obj_t* btn = lv_button_create(btnRow);
            lv_obj_set_flex_grow(btn, 1);
            lv_obj_set_style_min_width(btn, 108, 0);
            lv_obj_set_height(btn, 42);
            lv_obj_set_style_bg_color(btn, lv_color_hex(bgHex), 0);
            lv_obj_set_style_radius(btn, 10, 0);
            auto* act = new BtnAction{ ctx, res, persist };
            lv_obj_add_event_cb(btn, actionBtnEventCb, LV_EVENT_CLICKED, act);
            lv_obj_add_event_cb(btn, actionBtnEventCb, LV_EVENT_DELETE, act);

            lv_obj_t* lbl = lv_label_create(btn);
            lv_label_set_text(lbl, text);
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(lbl, lv_color_hex(0xFFFFFF), 0);
            lv_obj_center(lbl);
            return btn;
        };

        ctx->btnDeny = makeBtn(isEn ? "Deny" : "Denegar", 0xEF4444, GrantResult::Denied, false);
        ctx->btnOnce = makeBtn(isEn ? "Allow once" : "Permitir 1 vez", 0x0EA5E9, GrantResult::Allowed, false);
        if (ctx->allowRemember) {
            ctx->btnAlways = makeBtn(isEn ? "Always allow" : "Permitir siempre", 0x10B981, GrantResult::Allowed, true);
        }

        lv_group_t* grp = lv_group_get_default();
        if (grp) {
            lv_group_add_obj(grp, ctx->btnDeny);
            lv_group_add_obj(grp, ctx->btnOnce);
            if (ctx->btnAlways) lv_group_add_obj(grp, ctx->btnAlways);
            lv_group_focus_obj(ctx->btnDeny);
        }

        return mask;
    };
    modalReq.onDismissed = [ctx]() {
        ctx->ensureResolvedOnDismiss();
    };

    SystemModalCoordinator::getInstance().enqueue(std::move(modalReq));
}

} // namespace ui
} // namespace cbdos
