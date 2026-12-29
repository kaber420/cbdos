#include "AppDrawerView.hpp"
#include "../ShellLayoutManager.hpp"
#include "../UiMetrics.hpp"
#include "../UIManager.hpp"
#include "../themes/DefaultTheme.h"
#include "../assets/SystemIcons.hpp"
#include <algorithm>

namespace cbdos {
namespace ui {

AppDrawerView::AppDrawerView()
    : BaseView("Apps"),
      m_pager(nullptr),
      m_dotsBar(nullptr),
      m_ctxMask(nullptr),
      m_currentPage(0),
      m_longPressConsumed(false) {
}

bool AppDrawerView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    auto& registry = AppRegistry::getInstance();
    registry.initSystemApps();
    registry.rescanExternalApps();
    ShellLayoutManager::getInstance().load();

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_radius(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 0, 0);
    lv_obj_remove_flag(m_container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(m_container, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // Contenedor paginado horizontal con snap por página
    m_pager = lv_obj_create(m_container);
    lv_obj_set_width(m_pager, LV_PCT(100));
    lv_obj_set_flex_grow(m_pager, 1);
    lv_obj_set_style_bg_opa(m_pager, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_pager, 0, 0);
    lv_obj_set_style_radius(m_pager, 0, 0);
    lv_obj_set_style_pad_all(m_pager, 0, 0);
    lv_obj_set_style_pad_column(m_pager, 0, 0);
    lv_obj_set_flex_flow(m_pager, LV_FLEX_FLOW_ROW);
    lv_obj_set_scroll_dir(m_pager, LV_DIR_HOR);
    lv_obj_set_scroll_snap_x(m_pager, LV_SCROLL_SNAP_CENTER);
    lv_obj_add_flag(m_pager, LV_OBJ_FLAG_SCROLL_ONE);
    lv_obj_set_scrollbar_mode(m_pager, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_event_cb(m_pager, pagerScrollEventCb, LV_EVENT_SCROLL_END, this);

    // Barra inferior de indicadores de página (puntitos)
    m_dotsBar = lv_obj_create(m_container);
    lv_obj_set_size(m_dotsBar, LV_PCT(100), 24);
    lv_obj_set_style_bg_opa(m_dotsBar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_dotsBar, 0, 0);
    lv_obj_set_style_pad_all(m_dotsBar, 0, 0);
    lv_obj_set_style_pad_column(m_dotsBar, 8, 0);
    lv_obj_remove_flag(m_dotsBar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(m_dotsBar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_dotsBar, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    buildPages();
    return true;
}

void AppDrawerView::onDestroy() {
    hideContextMenu();
    m_cardObjs.clear();
    m_pages.clear();
    m_dots.clear();
    m_pager = nullptr;
    m_dotsBar = nullptr;
    BaseView::onDestroy();
}

void AppDrawerView::buildPages() {
    if (!m_container || !m_pager || !m_dotsBar) return;

    lv_obj_clean(m_pager);
    lv_obj_clean(m_dotsBar);
    m_pages.clear();
    m_dots.clear();
    m_cardObjs.clear();

    const auto metrics = UiMetrics::current();
    const int32_t itemWidth = metrics.appGridItemWidth();
    const int32_t iconSize = metrics.appGridIconSize();
    const int32_t iconRadius = metrics.appGridIconRadius();
    const int32_t iconPx = metrics.appGridGlyphSize();
    const int32_t gap = metrics.appGridGap();
    const int32_t colGap = std::max<int32_t>(10, (gap * 2) / 3);

    lv_obj_update_layout(m_container);
    int32_t availW = lv_obj_get_width(m_pager);
    int32_t availH = lv_obj_get_height(m_pager);
    if (availW <= 0) availW = metrics.width;
    if (availH <= 0) availH = std::max<int32_t>(160, static_cast<int32_t>(metrics.height) - 80);

    const int32_t cellW = itemWidth + colGap;
    const int32_t cellH = iconSize + 24 + gap;
    const int32_t cols = std::clamp<int32_t>((availW - gap) / cellW, 2, 5);
    const int32_t rows = std::clamp<int32_t>((availH - gap) / cellH, 2, 4);
    const size_t perPage = static_cast<size_t>(cols * rows);

    const auto& apps = AppRegistry::getInstance().getVisibleApps();
    const auto& shell = ShellLayoutManager::getInstance();
    const auto& palette = ThemeEngine::getInstance().getPalette();

    const size_t totalPages = apps.empty() ? 1 : (apps.size() + perPage - 1) / perPage;
    if (m_currentPage >= totalPages) {
        m_currentPage = totalPages - 1;
    }

    for (size_t p = 0; p < totalPages; ++p) {
        lv_obj_t* page = lv_obj_create(m_pager);
        lv_obj_set_size(page, LV_PCT(100), LV_PCT(100));
        lv_obj_set_style_bg_opa(page, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(page, 0, 0);
        lv_obj_set_style_radius(page, 0, 0);
        lv_obj_set_style_pad_hor(page, gap, 0);
        lv_obj_set_style_pad_ver(page, std::max<int32_t>(8, gap / 2), 0);
        lv_obj_set_style_pad_row(page, gap, 0);
        lv_obj_set_style_pad_column(page, colGap, 0);
        lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(page, LV_OBJ_FLAG_SNAPPABLE);
        lv_obj_set_flex_flow(page, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_flex_align(page, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        m_pages.push_back(page);

        const size_t start = p * perPage;
        const size_t end = std::min(apps.size(), start + perPage);

        for (size_t i = start; i < end; ++i) {
            const auto& app = apps[i];

            lv_obj_t* appItem = lv_obj_create(page);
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
            lv_obj_set_style_border_color(btnIcon, lv_color_hex(app.accentColor), 0);
            lv_obj_set_style_border_width(btnIcon, 1, 0);
            lv_obj_set_style_border_opa(btnIcon, LV_OPA_30, 0);
            lv_obj_set_style_shadow_width(btnIcon, 0, 0);
            lv_obj_set_style_pad_all(btnIcon, 0, 0);

            lv_obj_set_style_border_width(btnIcon, 2, LV_STATE_PRESSED);
            lv_obj_set_style_border_opa(btnIcon, LV_OPA_90, LV_STATE_PRESSED);
            lv_obj_set_style_bg_color(btnIcon, lv_color_hex(palette.panelBorder), LV_STATE_PRESSED);

            lv_obj_t* iconObj = nullptr;
            if (app.icon.type == IconType::SYSTEM_BUILTIN && !app.icon.source.empty()) {
                iconObj = SystemIcons::createIcon(btnIcon, app.icon.source, iconPx);
            }

            if (iconObj) {
                lv_obj_center(iconObj);
                lv_obj_remove_flag(iconObj, LV_OBJ_FLAG_CLICKABLE);
            } else {
                const char* symbolStr = !app.icon.fallbackSymbol.empty() ? app.icon.fallbackSymbol.c_str() : LV_SYMBOL_FILE;
                lv_obj_t* lblIcon = lv_label_create(btnIcon);
                lv_label_set_text(lblIcon, symbolStr);
                lv_obj_set_style_text_color(lblIcon, lv_color_hex(app.accentColor), 0);
                lv_obj_set_style_text_font(lblIcon, &lv_font_montserrat_24, 0);
                lv_obj_center(lblIcon);
            }

            if (shell.isInDashboard(app.id)) {
                lv_obj_t* dot = lv_obj_create(btnIcon);
                lv_obj_add_flag(dot, LV_OBJ_FLAG_IGNORE_LAYOUT);
                lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_remove_flag(dot, LV_OBJ_FLAG_SCROLLABLE);
                lv_obj_set_size(dot, 7, 7);
                lv_obj_align(dot, LV_ALIGN_TOP_RIGHT, -6, 6);
                lv_obj_set_style_radius(dot, 4, 0);
                lv_obj_set_style_border_width(dot, 0, 0);
                lv_obj_set_style_bg_color(dot, lv_color_hex(palette.accent), 0);
                lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
            }

            lv_obj_t* lblTitle = lv_label_create(appItem);
            lv_label_set_text(lblTitle, app.title.c_str());
            lv_obj_set_style_text_color(lblTitle, DefaultTheme::getTextColor(), 0);
            lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_12, 0);
            lv_obj_set_style_margin_top(lblTitle, 6, 0);
            lv_obj_set_style_text_align(lblTitle, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_width(lblTitle, itemWidth);
            lv_label_set_long_mode(lblTitle, LV_LABEL_LONG_DOT);

            lv_obj_set_user_data(btnIcon, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
            lv_obj_add_event_cb(btnIcon, cardEventCb, LV_EVENT_ALL, this);

            m_cardObjs.push_back(btnIcon);
        }

        // Puntito indicador de página
        lv_obj_t* dot = lv_obj_create(m_dotsBar);
        lv_obj_remove_flag(dot, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_border_width(dot, 0, 0);
        lv_obj_set_style_pad_all(dot, 0, 0);
        lv_obj_set_style_radius(dot, 3, 0);
        lv_obj_set_size(dot, 6, 6);
        lv_obj_set_user_data(dot, reinterpret_cast<void*>(static_cast<uintptr_t>(p)));
        lv_obj_add_event_cb(dot, dotClickEventCb, LV_EVENT_CLICKED, this);
        m_dots.push_back(dot);
    }

    updatePageDots(m_currentPage);
    if (m_currentPage < m_pages.size() && m_currentPage > 0) {
        lv_obj_scroll_to_view(m_pages[m_currentPage], LV_ANIM_OFF);
    }
}

void AppDrawerView::updatePageDots(size_t activePage) {
    m_currentPage = activePage;
    const auto& palette = ThemeEngine::getInstance().getPalette();

    for (size_t i = 0; i < m_dots.size(); ++i) {
        lv_obj_t* dot = m_dots[i];
        if (!dot || !lv_obj_is_valid(dot)) continue;
        bool active = (i == activePage);
        lv_obj_set_size(dot, active ? 18 : 6, 6);
        lv_obj_set_style_bg_color(dot, lv_color_hex(active ? palette.accent : palette.textSecondary), 0);
        lv_obj_set_style_bg_opa(dot, active ? LV_OPA_COVER : LV_OPA_40, 0);
    }
}

void AppDrawerView::pagerScrollEventCb(lv_event_t* e) {
    auto* self = static_cast<AppDrawerView*>(lv_event_get_user_data(e));
    if (!self || !self->m_pager || self->m_pages.empty()) return;

    int32_t pageW = lv_obj_get_width(self->m_pager);
    if (pageW <= 0) return;

    int32_t scrollX = lv_obj_get_scroll_x(self->m_pager);
    int32_t idx = (scrollX + pageW / 2) / pageW;
    idx = std::clamp<int32_t>(idx, 0, static_cast<int32_t>(self->m_pages.size()) - 1);
    self->updatePageDots(static_cast<size_t>(idx));
}

void AppDrawerView::dotClickEventCb(lv_event_t* e) {
    auto* self = static_cast<AppDrawerView*>(lv_event_get_user_data(e));
    auto* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !target) return;

    size_t idx = static_cast<size_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target)));
    if (idx < self->m_pages.size() && self->m_pages[idx] && lv_obj_is_valid(self->m_pages[idx])) {
        lv_obj_scroll_to_view(self->m_pages[idx], LV_ANIM_ON);
        self->updatePageDots(idx);
    }
}

void AppDrawerView::cardEventCb(lv_event_t* e) {
    auto* self = static_cast<AppDrawerView*>(lv_event_get_user_data(e));
    auto* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !target) return;

    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        self->m_longPressConsumed = false;
        return;
    }

    size_t idx = static_cast<size_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target)));
    const auto& apps = AppRegistry::getInstance().getVisibleApps();
    if (idx >= apps.size()) return;
    const auto& app = apps[idx];

    if (code == LV_EVENT_LONG_PRESSED) {
        self->m_longPressConsumed = true;
        self->showAppContextMenu(app.id, app.title);
    } else if (code == LV_EVENT_CLICKED) {
        if (self->m_longPressConsumed) {
            self->m_longPressConsumed = false;
            return;
        }
        if (app.launchAction) {
            app.launchAction();
        }
    }
}

void AppDrawerView::showAppContextMenu(const std::string& appId, const std::string& appTitle) {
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

    lv_obj_t* btnDash = lv_button_create(card);
    lv_obj_set_size(btnDash, LV_PCT(100), 42);
    DefaultTheme::applyButton(btnDash, 10);
    lv_obj_t* lblDash = lv_label_create(btnDash);
    lv_label_set_text(lblDash, shell.isInDashboard(appId) ? "Quitar del Dashboard" : "Añadir al Dashboard");
    lv_obj_set_style_text_color(lblDash, lv_color_hex(palette.textPrimary), 0);
    lv_obj_set_style_text_font(lblDash, &lv_font_montserrat_14, 0);
    lv_obj_center(lblDash);
    lv_obj_add_event_cb(btnDash, toggleDashboardBtnCb, LV_EVENT_CLICKED, this);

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

void AppDrawerView::hideContextMenu() {
    if (m_ctxMask && lv_obj_is_valid(m_ctxMask)) {
        lv_obj_delete_async(m_ctxMask);
        m_ctxMask = nullptr;
    }
}

void AppDrawerView::backdropEventCb(lv_event_t* e) {
    auto* self = static_cast<AppDrawerView*>(lv_event_get_user_data(e));
    if (self && lv_event_get_target(e) == self->m_ctxMask) {
        self->hideContextMenu();
    }
}

void AppDrawerView::toggleDashboardBtnCb(lv_event_t* e) {
    auto* self = static_cast<AppDrawerView*>(lv_event_get_user_data(e));
    if (!self) return;

    bool added = ShellLayoutManager::getInstance().toggleDashboardApp(self->m_selectedAppId);
    UIManager::showToast(added ? "Añadida al Dashboard" : "Quitada del Dashboard");
    self->hideContextMenu();
    self->buildPages();
}

void AppDrawerView::toggleRailBtnCb(lv_event_t* e) {
    auto* self = static_cast<AppDrawerView*>(lv_event_get_user_data(e));
    if (!self) return;

    bool added = ShellLayoutManager::getInstance().toggleRailEntry(self->m_selectedAppId);
    UIManager::showToast(added ? "Añadida a la Barra Lateral" : "Quitada de la Barra Lateral");
    self->hideContextMenu();
}

void AppDrawerView::closeMenuBtnCb(lv_event_t* e) {
    auto* self = static_cast<AppDrawerView*>(lv_event_get_user_data(e));
    if (self) {
        self->hideContextMenu();
    }
}

void AppDrawerView::onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) {
    (void)theme;
    (void)palette;
    if (!m_container || !lv_obj_is_valid(m_container)) return;
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    updatePageDots(m_currentPage);
}

} // namespace ui
} // namespace cbdos
