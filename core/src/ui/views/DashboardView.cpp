#include "DashboardView.hpp"
#include "../ShellLayoutManager.hpp"
#include "../UiMetrics.hpp"
#include "../AppRegistry.hpp"
#include "../UIManager.hpp"
#include "../themes/DefaultTheme.h"
#include "../assets/SystemIcons.hpp"
#include "cbdos/language.hpp"
#include <algorithm>

namespace cbdos {
namespace ui {

DashboardView::DashboardView()
    : BaseView(cbdos::lang::tr(cbdos::lang::StrId::STR_DASHBOARD)),
      m_ctxMask(nullptr),
      m_longPressConsumed(false),
      m_firstShow(true) {
}

bool DashboardView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    auto& registry = AppRegistry::getInstance();
    registry.initSystemApps();
    registry.rescanExternalApps();
    ShellLayoutManager::getInstance().load();

    // Contenedor principal con scroll vertical suave (Fondo transparente para ver el Wallpaper)
    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_radius(m_container, 0, 0);
    lv_obj_set_scrollbar_mode(m_container, LV_SCROLLBAR_MODE_AUTO);

    setupLayout();
    createCards();
    m_firstShow = true;
    return true;
}

void DashboardView::onShow() {
    BaseView::onShow();
    if (m_firstShow) {
        m_firstShow = false;
        return;
    }
    // Refrescar el escritorio al regresar (por si cambió desde AppDrawerView o TopBar/SideBar)
    if (m_container && lv_obj_is_valid(m_container)) {
        lv_obj_clean(m_container);
        setupLayout();
        createCards();
    }
}

void DashboardView::onDestroy() {
    hideContextMenu();
    m_cardObjs.clear();
    m_displayedAppIds.clear();
    BaseView::onDestroy();
}

void DashboardView::setupLayout() {
    const auto metrics = UiMetrics::current();
    const int32_t gap = metrics.appGridGap();

    // Flex Wrap proporcional sin breakpoints hardcodeados por resolución
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(m_container, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(m_container, gap, 0);
    lv_obj_set_style_pad_column(m_container, std::max<int32_t>(6, gap / 2), 0);
    lv_obj_set_style_pad_hor(m_container, gap, 0);
    lv_obj_set_style_pad_ver(m_container, gap, 0);
}

void DashboardView::createCards() {
    if (!m_container || !lv_obj_is_valid(m_container)) return;

    const auto metrics = UiMetrics::current();
    const int32_t itemWidth = metrics.appGridItemWidth();
    const int32_t iconSize = metrics.appGridIconSize();
    const int32_t iconRadius = metrics.appGridIconRadius();
    const int32_t iconPx = metrics.appGridGlyphSize();

    auto& registry = AppRegistry::getInstance();
    const auto& dashIds = ShellLayoutManager::getInstance().getDashboardApps();
    const auto& palette = ThemeEngine::getInstance().getPalette();

    m_cardObjs.clear();
    m_displayedAppIds.clear();

    for (const auto& id : dashIds) {
        const AppDescriptor* app = registry.findApp(id);
        if (!app) continue;

        size_t slotIdx = m_displayedAppIds.size();
        m_displayedAppIds.push_back(app->id);

        lv_obj_t* appItem = lv_obj_create(m_container);
        lv_obj_set_size(appItem, itemWidth, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(appItem, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(appItem, 0, 0);
        lv_obj_set_style_pad_all(appItem, 0, 0);
        DefaultTheme::disableScroll(appItem);

        lv_obj_set_flex_flow(appItem, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(appItem, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t* btnIcon = lv_button_create(appItem);
        lv_obj_set_size(btnIcon, iconSize, iconSize);
        lv_obj_set_style_radius(btnIcon, iconRadius, 0);
        lv_obj_set_style_bg_color(btnIcon, lv_color_hex(palette.panel), 0);
        lv_obj_set_style_bg_opa(btnIcon, LV_OPA_60, 0);
        lv_obj_set_style_border_color(btnIcon, lv_color_hex(app->accentColor), 0);
        lv_obj_set_style_border_width(btnIcon, 1, 0);
        lv_obj_set_style_border_opa(btnIcon, LV_OPA_60, 0);
        lv_obj_set_style_shadow_width(btnIcon, 12, 0);
        lv_obj_set_style_shadow_color(btnIcon, lv_color_black(), 0);
        lv_obj_set_style_shadow_opa(btnIcon, LV_OPA_40, 0);
        lv_obj_set_style_pad_all(btnIcon, 0, 0);

        lv_obj_set_style_border_width(btnIcon, 2, LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(btnIcon, LV_OPA_100, LV_STATE_PRESSED);
        lv_obj_set_style_shadow_width(btnIcon, 20, LV_STATE_PRESSED);
        lv_obj_set_style_shadow_color(btnIcon, lv_color_hex(app->accentColor), LV_STATE_PRESSED);
        lv_obj_set_style_shadow_opa(btnIcon, LV_OPA_80, LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(btnIcon, lv_color_hex(palette.panelBorder), LV_STATE_PRESSED);

        lv_obj_t* iconObj = nullptr;
        if (app->icon.type == IconType::SYSTEM_BUILTIN && !app->icon.source.empty()) {
            iconObj = SystemIcons::createIcon(btnIcon, app->icon.source, iconPx);
        }

        if (iconObj) {
            lv_obj_center(iconObj);
            lv_obj_remove_flag(iconObj, LV_OBJ_FLAG_CLICKABLE);
        } else {
            const char* symbolStr = !app->icon.fallbackSymbol.empty() ? app->icon.fallbackSymbol.c_str() : LV_SYMBOL_FILE;
            lv_obj_t* lblIcon = lv_label_create(btnIcon);
            lv_label_set_text(lblIcon, symbolStr);
            lv_obj_set_style_text_color(lblIcon, lv_color_hex(app->accentColor), 0);
            lv_obj_set_style_text_font(lblIcon, &lv_font_montserrat_24, 0);
            lv_obj_center(lblIcon);
        }

        lv_obj_t* lblTitle = lv_label_create(appItem);
        lv_label_set_text(lblTitle, app->title.c_str());
        lv_obj_set_style_text_color(lblTitle, DefaultTheme::getTextColor(), 0);
        lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_12, 0);
        lv_obj_set_style_margin_top(lblTitle, 6, 0);
        lv_obj_set_style_text_align(lblTitle, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_width(lblTitle, itemWidth);
        lv_label_set_long_mode(lblTitle, LV_LABEL_LONG_DOT);

        lv_obj_set_user_data(btnIcon, reinterpret_cast<void*>(static_cast<uintptr_t>(slotIdx)));
        lv_obj_add_event_cb(btnIcon, cardEventCb, LV_EVENT_ALL, this);

        m_cardObjs.push_back(btnIcon);
    }

    // Acceso al cajón de Apps en TopBar o si el Dashboard está vacío
    const bool showAppsShortcut =
        (UIManager::getInstance().getResolvedHeaderLayout() == HeaderLayoutResolved::TopBar) ||
        m_displayedAppIds.empty();

    if (showAppsShortcut) {
        lv_obj_t* appItem = lv_obj_create(m_container);
        lv_obj_set_size(appItem, itemWidth, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(appItem, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(appItem, 0, 0);
        lv_obj_set_style_pad_all(appItem, 0, 0);
        DefaultTheme::disableScroll(appItem);

        lv_obj_set_flex_flow(appItem, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(appItem, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t* btnIcon = lv_button_create(appItem);
        lv_obj_set_size(btnIcon, iconSize, iconSize);
        lv_obj_set_style_radius(btnIcon, iconRadius, 0);
        lv_obj_set_style_bg_color(btnIcon, lv_color_hex(palette.panel), 0);
        lv_obj_set_style_bg_opa(btnIcon, LV_OPA_80, 0);
        lv_obj_set_style_border_color(btnIcon, lv_color_hex(palette.accent), 0);
        lv_obj_set_style_border_width(btnIcon, 1, 0);
        lv_obj_set_style_pad_all(btnIcon, 0, 0);

        lv_obj_t* lblIcon = lv_label_create(btnIcon);
        lv_label_set_text(lblIcon, LV_SYMBOL_LIST);
        lv_obj_set_style_text_color(lblIcon, lv_color_hex(palette.accent), 0);
        lv_obj_set_style_text_font(lblIcon, &lv_font_montserrat_24, 0);
        lv_obj_center(lblIcon);

        lv_obj_t* lblTitle = lv_label_create(appItem);
        lv_label_set_text(lblTitle, "Apps");
        lv_obj_set_style_text_color(lblTitle, DefaultTheme::getTextColor(), 0);
        lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_12, 0);
        lv_obj_set_style_margin_top(lblTitle, 6, 0);
        lv_obj_set_style_text_align(lblTitle, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_width(lblTitle, itemWidth);

        lv_obj_add_event_cb(btnIcon, appsShortcutEventCb, LV_EVENT_CLICKED, this);
        m_cardObjs.push_back(btnIcon);
    }
}

void DashboardView::cardEventCb(lv_event_t* e) {
    auto* self = static_cast<DashboardView*>(lv_event_get_user_data(e));
    auto* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !target) return;

    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        self->m_longPressConsumed = false;
        return;
    }

    size_t idx = static_cast<size_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target)));
    if (idx >= self->m_displayedAppIds.size()) return;

    const AppDescriptor* app = AppRegistry::getInstance().findApp(self->m_displayedAppIds[idx]);
    if (!app) return;

    if (code == LV_EVENT_LONG_PRESSED) {
        self->m_longPressConsumed = true;
        self->showAppContextMenu(app->id, app->title);
    } else if (code == LV_EVENT_CLICKED) {
        if (self->m_longPressConsumed) {
            self->m_longPressConsumed = false;
            return;
        }
        if (app->launchAction) {
            app->launchAction();
        }
    }
}

void DashboardView::appsShortcutEventCb(lv_event_t* e) {
    (void)e;
    UIManager::getInstance().openAppDrawer();
}

void DashboardView::showAppContextMenu(const std::string& appId, const std::string& appTitle) {
    hideContextMenu();

    m_selectedAppId = appId;
    m_selectedAppTitle = appTitle;

    const auto metrics = UiMetrics::current();
    const auto& palette = ThemeEngine::getInstance().getPalette();
    auto& shell = ShellLayoutManager::getInstance();

    m_ctxMask = lv_obj_create(lv_layer_top());
    lv_obj_remove_flag(m_ctxMask, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(m_ctxMask, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(m_ctxMask, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(m_ctxMask, 0, 0);
    lv_obj_set_style_bg_color(m_ctxMask, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(m_ctxMask, LV_OPA_60, 0);
    lv_obj_set_style_border_width(m_ctxMask, 0, 0);
    lv_obj_set_style_pad_all(m_ctxMask, 12, 0);
    lv_obj_add_event_cb(m_ctxMask, backdropEventCb, LV_EVENT_CLICKED, this);

    lv_obj_t* card = lv_obj_create(m_ctxMask);
    applyAdaptiveModalSize(card, metrics, 320, 260);
    DefaultTheme::applyRaisedCard(card, 16);
    lv_obj_center(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(card, 16, 0);
    lv_obj_set_style_pad_row(card, 10, 0);

    lv_obj_t* title = lv_label_create(card);
    lv_label_set_text(title, appTitle.c_str());
    lv_obj_set_style_text_color(title, lv_color_hex(palette.textPrimary), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);

    lv_obj_t* btnRemove = lv_button_create(card);
    lv_obj_set_size(btnRemove, LV_PCT(100), 42);
    DefaultTheme::applyButton(btnRemove, 10);
    lv_obj_t* lblRemove = lv_label_create(btnRemove);
    lv_label_set_text(lblRemove, "Quitar del Dashboard");
    lv_obj_set_style_text_color(lblRemove, lv_color_hex(palette.textPrimary), 0);
    lv_obj_set_style_text_font(lblRemove, &lv_font_montserrat_14, 0);
    lv_obj_center(lblRemove);
    lv_obj_add_event_cb(btnRemove, removeDashboardBtnCb, LV_EVENT_CLICKED, this);

    lv_obj_t* btnRail = lv_button_create(card);
    lv_obj_set_size(btnRail, LV_PCT(100), 42);
    DefaultTheme::applyButton(btnRail, 10);
    lv_obj_t* lblRail = lv_label_create(btnRail);
    lv_label_set_text(lblRail, shell.isInRail(appId) ? "Quitar de la Barra Lateral" : "Añadir a la Barra Lateral");
    lv_obj_set_style_text_color(lblRail, lv_color_hex(palette.textPrimary), 0);
    lv_obj_set_style_text_font(lblRail, &lv_font_montserrat_14, 0);
    lv_obj_center(lblRail);
    lv_obj_add_event_cb(btnRail, toggleRailBtnCb, LV_EVENT_CLICKED, this);

    lv_obj_t* btnClose = lv_button_create(card);
    lv_obj_set_size(btnClose, LV_PCT(100), 36);
    lv_obj_set_style_bg_opa(btnClose, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btnClose, 0, 0);
    lv_obj_t* lblClose = lv_label_create(btnClose);
    lv_label_set_text(lblClose, "Cerrar");
    lv_obj_set_style_text_color(lblClose, lv_color_hex(palette.textSecondary), 0);
    lv_obj_set_style_text_font(lblClose, &lv_font_montserrat_14, 0);
    lv_obj_center(lblClose);
    lv_obj_add_event_cb(btnClose, closeMenuBtnCb, LV_EVENT_CLICKED, this);
}

void DashboardView::hideContextMenu() {
    if (m_ctxMask && lv_obj_is_valid(m_ctxMask)) {
        lv_obj_delete_async(m_ctxMask);
        m_ctxMask = nullptr;
    }
}

void DashboardView::backdropEventCb(lv_event_t* e) {
    auto* self = static_cast<DashboardView*>(lv_event_get_user_data(e));
    if (self && lv_event_get_target(e) == self->m_ctxMask) {
        self->hideContextMenu();
    }
}

void DashboardView::removeDashboardBtnCb(lv_event_t* e) {
    auto* self = static_cast<DashboardView*>(lv_event_get_user_data(e));
    if (!self) return;

    if (ShellLayoutManager::getInstance().isInDashboard(self->m_selectedAppId)) {
        ShellLayoutManager::getInstance().toggleDashboardApp(self->m_selectedAppId);
        UIManager::showToast("Quitada del Dashboard");
    }
    self->hideContextMenu();

    if (self->m_container && lv_obj_is_valid(self->m_container)) {
        lv_obj_clean(self->m_container);
        self->createCards();
    }
}

void DashboardView::toggleRailBtnCb(lv_event_t* e) {
    auto* self = static_cast<DashboardView*>(lv_event_get_user_data(e));
    if (!self) return;

    bool added = ShellLayoutManager::getInstance().toggleRailEntry(self->m_selectedAppId);
    UIManager::showToast(added ? "Añadida a la Barra Lateral" : "Quitada de la Barra Lateral");
    self->hideContextMenu();
}

void DashboardView::closeMenuBtnCb(lv_event_t* e) {
    auto* self = static_cast<DashboardView*>(lv_event_get_user_data(e));
    if (self) {
        self->hideContextMenu();
    }
}

void DashboardView::onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) {
    (void)theme;
    (void)palette;
    if (!m_container || !lv_obj_is_valid(m_container)) return;
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
}

} // namespace ui
} // namespace cbdos
