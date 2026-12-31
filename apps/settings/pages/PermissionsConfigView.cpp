#include "PermissionsConfigView.hpp"
#include "UIManager.hpp"
#include "themes/DefaultTheme.h"
#include "../lang.hpp"
#include "cbdos/permissions.hpp"
#include <cstdio>
#include <string>

namespace cbdos {
namespace ui {

using cbdos::permissions::AppRule;
using cbdos::permissions::Capability;
using cbdos::permissions::GlobalPolicy;
using cbdos::permissions::PermissionManager;
namespace settings_lang = cbdos::apps::settings::lang;

namespace {

const char* capIcon(Capability cap) {
    switch (cap) {
        case Capability::Camera:     return LV_SYMBOL_EYE_OPEN;
        case Capability::Microphone: return LV_SYMBOL_AUDIO;
        case Capability::Hid:        return LV_SYMBOL_KEYBOARD;
        case Capability::Network:    return LV_SYMBOL_WIFI;
        case Capability::Jp1:        return LV_SYMBOL_USB;
        default:                     return LV_SYMBOL_WARNING;
    }
}

uint32_t capAccent(Capability cap) {
    switch (cap) {
        case Capability::Camera:     return 0xEF4444;
        case Capability::Microphone: return 0xF97316;
        case Capability::Hid:        return 0xFBBF24;
        case Capability::Network:    return 0x38BDF8;
        case Capability::Jp1:        return 0xA78BFA;
        default:                     return 0x94A3B8;
    }
}

const char* ruleLabel(AppRule rule) {
    switch (rule) {
        case AppRule::Allow: return settings_lang::tr(settings_lang::Key::PERM_RULE_ALLOW);
        case AppRule::Deny:  return settings_lang::tr(settings_lang::Key::PERM_RULE_DENY);
        case AppRule::Ask:
        default:             return settings_lang::tr(settings_lang::Key::PERM_RULE_ASK);
    }
}

uint32_t ruleColor(AppRule rule) {
    switch (rule) {
        case AppRule::Allow: return 0x10B981;
        case AppRule::Deny:  return 0xEF4444;
        case AppRule::Ask:
        default:             return 0x64748B;
    }
}

AppRule nextRule(AppRule rule) {
    switch (rule) {
        case AppRule::Ask:   return AppRule::Allow;
        case AppRule::Allow: return AppRule::Deny;
        case AppRule::Deny:
        default:             return AppRule::Ask;
    }
}

struct PolicyBtnCtx {
    PermissionsConfigView* view;
    Capability cap;
    GlobalPolicy policy;
};

struct CutBtnCtx {
    PermissionsConfigView* view;
    Capability cap;
};

struct RuleBtnCtx {
    PermissionsConfigView* view;
    Capability cap;
    std::string appId;
    std::string appName;
    AppRule next;
};

struct DelRuleBtnCtx {
    PermissionsConfigView* view;
    Capability cap;
    std::string appId;
};

template <typename T>
static void deleteCtxOnDestroy(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_DELETE) {
        delete static_cast<T*>(lv_event_get_user_data(e));
    }
}

} // namespace

PermissionsConfigView::PermissionsConfigView()
    : BaseView(settings_lang::tr(settings_lang::Key::CFG_PERMISSIONS), ViewMode::Solid) {
}

bool PermissionsConfigView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 8, 0);
    lv_obj_set_style_pad_bottom(m_container, 24, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_container, 12, 0);
    lv_obj_set_scrollbar_mode(m_container, LV_SCROLLBAR_MODE_AUTO);

    m_listContainer = m_container;
    rebuildContent();
    return true;
}

void PermissionsConfigView::onShow() {
    BaseView::onShow();
    rebuildContent();
}

void PermissionsConfigView::onDestroy() {
    m_listContainer = nullptr;
    BaseView::onDestroy();
}

void PermissionsConfigView::rebuildContent() {
    if (!m_listContainer || !lv_obj_is_valid(m_listContainer)) return;

    lv_obj_clean(m_listContainer);

    const size_t count = static_cast<size_t>(Capability::Count);
    for (size_t i = 0; i < count; ++i) {
        buildCapabilityCard(static_cast<Capability>(i));
    }
}

void PermissionsConfigView::buildCapabilityCard(Capability cap) {
    auto& pm = PermissionManager::getInstance();
    const bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    const uint32_t accent = capAccent(cap);
    const GlobalPolicy curPol = pm.getGlobalPolicy(cap);
    const bool inUse = pm.isCapabilityInUse(cap);

    lv_obj_t* card = lv_obj_create(m_listContainer);
    lv_obj_set_size(card, LV_PCT(100), LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(card, 14);
    lv_obj_set_style_border_color(card, lv_color_hex(inUse ? accent : 0x2A2E3D), 0);
    lv_obj_set_style_border_width(card, inUse ? 2 : 1, 0);
    lv_obj_set_style_pad_all(card, 12, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 8, 0);
    DefaultTheme::disableScroll(card);

    // Cabecera: icono + nombre + estado activo + botón cortar ahora
    lv_obj_t* headerRow = lv_obj_create(card);
    lv_obj_set_size(headerRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(headerRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(headerRow, 0, 0);
    lv_obj_set_style_pad_all(headerRow, 0, 0);
    lv_obj_set_flex_flow(headerRow, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(headerRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(headerRow, 6, 0);
    DefaultTheme::disableScroll(headerRow);

    char titleBuf[64];
    snprintf(titleBuf, sizeof(titleBuf), "%s  %s",
             capIcon(cap), cbdos::permissions::capabilityName(cap, isEn));
    lv_obj_t* lblTitle = lv_label_create(headerRow);
    lv_label_set_text(lblTitle, titleBuf);
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lblTitle, lv_color_hex(accent), 0);

    if (inUse) {
        lv_obj_t* activeRow = lv_obj_create(headerRow);
        lv_obj_set_size(activeRow, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(activeRow, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(activeRow, 0, 0);
        lv_obj_set_style_pad_all(activeRow, 0, 0);
        lv_obj_set_flex_flow(activeRow, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(activeRow, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(activeRow, 6, 0);
        DefaultTheme::disableScroll(activeRow);

        std::string activeApp = pm.getActiveAppName(cap);
        char useBuf[64];
        snprintf(useBuf, sizeof(useBuf),
                 settings_lang::tr(settings_lang::Key::PERM_IN_USE_FMT),
                 activeApp.empty() ? "App" : activeApp.c_str());
        lv_obj_t* lblUse = lv_label_create(activeRow);
        lv_label_set_text(lblUse, useBuf);
        lv_obj_set_style_text_font(lblUse, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblUse, lv_color_hex(0xFCA5A5), 0);

        lv_obj_t* btnCut = lv_button_create(activeRow);
        lv_obj_set_size(btnCut, LV_SIZE_CONTENT, 30);
        lv_obj_set_style_bg_color(btnCut, lv_color_hex(0xDC2626), 0);
        lv_obj_set_style_radius(btnCut, 8, 0);
        lv_obj_set_style_pad_hor(btnCut, 10, 0);

        auto* cutCtx = new CutBtnCtx{ this, cap };
        lv_obj_add_event_cb(btnCut, [](lv_event_t* e) {
            auto* c = static_cast<CutBtnCtx*>(lv_event_get_user_data(e));
            if (!c) return;
            PermissionManager::getInstance().revokeActive(c->cap);
            UIManager::showToast(settings_lang::tr(settings_lang::Key::PERM_TOAST_CUT));
            c->view->rebuildContent();
        }, LV_EVENT_CLICKED, cutCtx);
        lv_obj_add_event_cb(btnCut, deleteCtxOnDestroy<CutBtnCtx>, LV_EVENT_DELETE, cutCtx);

        lv_obj_t* lblCut = lv_label_create(btnCut);
        lv_label_set_text(lblCut, settings_lang::tr(settings_lang::Key::PERM_CUT_NOW));
        lv_obj_set_style_text_font(lblCut, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblCut, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(lblCut);
    }

    // Selector de política global (Preguntar / Por app / Bloqueado)
    lv_obj_t* polRow = lv_obj_create(card);
    lv_obj_set_size(polRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(polRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(polRow, 0, 0);
    lv_obj_set_style_pad_all(polRow, 0, 0);
    lv_obj_set_flex_flow(polRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(polRow, 6, 0);
    DefaultTheme::disableScroll(polRow);

    struct PolOpt {
        GlobalPolicy pol;
        settings_lang::Key key;
        uint32_t activeColor;
    };
    const PolOpt opts[3] = {
        { GlobalPolicy::AskEveryTime, settings_lang::Key::PERM_POLICY_ASK, 0x0EA5E9 },
        { GlobalPolicy::PerApp,       settings_lang::Key::PERM_POLICY_PER_APP, 0x10B981 },
        { GlobalPolicy::Blocked,      settings_lang::Key::PERM_POLICY_BLOCKED, 0xEF4444 }
    };

    for (const auto& opt : opts) {
        bool selected = (curPol == opt.pol);
        lv_obj_t* btn = lv_button_create(polRow);
        lv_obj_set_flex_grow(btn, 1);
        lv_obj_set_height(btn, 36);
        lv_obj_set_style_radius(btn, 8, 0);
        lv_obj_set_style_bg_color(btn, lv_color_hex(selected ? opt.activeColor : 0x1E2230), 0);
        lv_obj_set_style_border_color(btn, lv_color_hex(selected ? opt.activeColor : 0x3B4252), 0);
        lv_obj_set_style_border_width(btn, 1, 0);
        lv_obj_set_style_shadow_width(btn, 0, 0);

        auto* pCtx = new PolicyBtnCtx{ this, cap, opt.pol };
        lv_obj_add_event_cb(btn, [](lv_event_t* e) {
            auto* c = static_cast<PolicyBtnCtx*>(lv_event_get_user_data(e));
            if (!c) return;
            PermissionManager::getInstance().setGlobalPolicy(c->cap, c->policy);
            UIManager::showToast(settings_lang::tr(settings_lang::Key::PERM_TOAST_POLICY));
            c->view->rebuildContent();
        }, LV_EVENT_CLICKED, pCtx);
        lv_obj_add_event_cb(btn, deleteCtxOnDestroy<PolicyBtnCtx>, LV_EVENT_DELETE, pCtx);

        lv_obj_t* lbl = lv_label_create(btn);
        lv_label_set_text(lbl, settings_lang::tr(opt.key));
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lbl, lv_color_hex(selected ? 0xFFFFFF : 0xCBD5E1), 0);
        lv_obj_center(lbl);
    }

    // Reglas guardadas por app nativa
    const auto rules = pm.getAppRules(cap);
    if (rules.empty()) {
        lv_obj_t* lblEmpty = lv_label_create(card);
        lv_label_set_text(lblEmpty, settings_lang::tr(settings_lang::Key::PERM_NO_RULES));
        lv_obj_set_style_text_font(lblEmpty, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblEmpty, DefaultTheme::getMutedTextColor(), 0);
        return;
    }

    for (const auto& entry : rules) {
        lv_obj_t* row = lv_obj_create(card);
        lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
        DefaultTheme::applySunkenCard(row, 8);
        lv_obj_set_style_pad_hor(row, 10, 0);
        lv_obj_set_style_pad_ver(row, 6, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, 6, 0);
        DefaultTheme::disableScroll(row);

        lv_obj_t* lblApp = lv_label_create(row);
        lv_label_set_text(lblApp, entry.appName.c_str());
        lv_obj_set_flex_grow(lblApp, 1);
        lv_label_set_long_mode(lblApp, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(lblApp, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblApp, DefaultTheme::getTextColor(), 0);

        lv_obj_t* btnToggle = lv_button_create(row);
        lv_obj_set_size(btnToggle, LV_SIZE_CONTENT, 28);
        lv_obj_set_style_bg_color(btnToggle, lv_color_hex(ruleColor(entry.rule)), 0);
        lv_obj_set_style_radius(btnToggle, 6, 0);
        lv_obj_set_style_pad_hor(btnToggle, 8, 0);
        lv_obj_set_style_shadow_width(btnToggle, 0, 0);

        auto* rCtx = new RuleBtnCtx{ this, cap, entry.appId, entry.appName, nextRule(entry.rule) };
        lv_obj_add_event_cb(btnToggle, [](lv_event_t* e) {
            auto* c = static_cast<RuleBtnCtx*>(lv_event_get_user_data(e));
            if (!c) return;
            PermissionManager::getInstance().setAppRule(c->cap, c->appId, c->appName, c->next);
            UIManager::showToast(settings_lang::tr(settings_lang::Key::PERM_TOAST_RULE_UPD));
            c->view->rebuildContent();
        }, LV_EVENT_CLICKED, rCtx);
        lv_obj_add_event_cb(btnToggle, deleteCtxOnDestroy<RuleBtnCtx>, LV_EVENT_DELETE, rCtx);

        lv_obj_t* lblRule = lv_label_create(btnToggle);
        lv_label_set_text(lblRule, ruleLabel(entry.rule));
        lv_obj_set_style_text_font(lblRule, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblRule, lv_color_hex(0xFFFFFF), 0);
        lv_obj_center(lblRule);

        lv_obj_t* btnDel = lv_button_create(row);
        lv_obj_set_size(btnDel, 28, 28);
        lv_obj_set_style_bg_color(btnDel, lv_color_hex(0x334155), 0);
        lv_obj_set_style_radius(btnDel, 6, 0);
        lv_obj_set_style_pad_all(btnDel, 0, 0);
        lv_obj_set_style_shadow_width(btnDel, 0, 0);

        auto* dCtx = new DelRuleBtnCtx{ this, cap, entry.appId };
        lv_obj_add_event_cb(btnDel, [](lv_event_t* e) {
            auto* c = static_cast<DelRuleBtnCtx*>(lv_event_get_user_data(e));
            if (!c) return;
            PermissionManager::getInstance().removeAppRule(c->cap, c->appId);
            UIManager::showToast(settings_lang::tr(settings_lang::Key::PERM_TOAST_RULE_DEL));
            c->view->rebuildContent();
        }, LV_EVENT_CLICKED, dCtx);
        lv_obj_add_event_cb(btnDel, deleteCtxOnDestroy<DelRuleBtnCtx>, LV_EVENT_DELETE, dCtx);

        lv_obj_t* lblDel = lv_label_create(btnDel);
        lv_label_set_text(lblDel, LV_SYMBOL_TRASH);
        lv_obj_set_style_text_font(lblDel, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblDel, lv_color_hex(0xEF4444), 0);
        lv_obj_center(lblDel);
    }
}

} // namespace ui
} // namespace cbdos
