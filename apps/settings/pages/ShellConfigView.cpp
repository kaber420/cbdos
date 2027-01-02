#include "ShellConfigView.hpp"
#include "ShellLayoutManager.hpp"
#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "UiMetrics.hpp"
#include "themes/DefaultTheme.h"
#include "cbdos/config_manager.hpp"
#include "cbdos/language.hpp"
#include "cbdos_build_profile.h"

namespace cbdos {
namespace ui {

static const char* policyDisplayName(HeaderLayoutPolicy policy, bool isEnglish) {
    switch (policy) {
        case HeaderLayoutPolicy::TopBar:
            return isEnglish ? "Top Bar" : "Barra Superior";
        case HeaderLayoutPolicy::SideBarDocked:
            return isEnglish ? "Docked SideBar" : "Barra Lateral Fija";
        case HeaderLayoutPolicy::SideBarOverlay:
            return isEnglish ? "Overlay SideBar (Gesture)" : "Barra Lateral Ocultable";
        case HeaderLayoutPolicy::Auto:
        default:
            return isEnglish ? "Auto (Adaptive)" : "Auto (Adaptativa)";
    }
}

static const char* surfaceDisplayName(cbdos::theme::SurfaceStyle style, bool isEnglish) {
    switch (style) {
        case cbdos::theme::SurfaceStyle::Frosted:
            return "Frosted";
        case cbdos::theme::SurfaceStyle::Solid:
            return isEnglish ? "Solid" : "Solido";
        case cbdos::theme::SurfaceStyle::Translucent:
        default:
            return isEnglish ? "Translucent" : "Translucido";
    }
}

static const char* themeTypeToId(cbdos::theme::ThemeType theme) {
    switch (theme) {
        case cbdos::theme::ThemeType::Matrix:
            return "matrix";
        case cbdos::theme::ThemeType::SolarAmber:
            return "solar";
        case cbdos::theme::ThemeType::Graphite:
            return "graphite";
        case cbdos::theme::ThemeType::Frosted:
            return "frosted";
        case cbdos::theme::ThemeType::Cyberpunk:
        default:
            return "cyberpunk";
    }
}

ShellConfigView::ShellConfigView()
    : BaseView(cbdos::lang::getLanguage() == cbdos::lang::Lang::EN
               ? "System Bar & Shell"
               : "Barra y Shell"),
      m_pickerMask(nullptr),
      m_pickerForRail(false) {
}

bool ShellConfigView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    AppRegistry::getInstance().initSystemApps();
    ShellLayoutManager::getInstance().load();

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_radius(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 10, 0);
    lv_obj_set_style_pad_bottom(m_container, 24, 0);
    lv_obj_set_style_pad_row(m_container, 12, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_add_flag(m_container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(m_container, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(m_container, LV_SCROLLBAR_MODE_AUTO);

    rebuildContent();
    return true;
}

void ShellConfigView::onDestroy() {
    hideAddPicker();
    m_railIds.clear();
    m_dashIds.clear();
    m_pickerIds.clear();
    BaseView::onDestroy();
}

void ShellConfigView::onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) {
    (void)theme;
    (void)palette;
    if (m_container && lv_obj_is_valid(m_container)) {
        rebuildContent();
    }
}

std::string ShellConfigView::resolveEntryLabel(const std::string& id, bool isEnglish) const {
    if (id == ShellLayoutManager::RAIL_SYS_HOME) {
        return isEnglish ? "Home (System)" : "Inicio (Sistema)";
    }
    if (id == ShellLayoutManager::RAIL_SYS_APPS) {
        return isEnglish ? "App Drawer (System)" : "Menu de Apps (Sistema)";
    }
    if (id == ShellLayoutManager::RAIL_SYS_SETTINGS) {
        return isEnglish ? "Settings (System)" : "Configuracion (Sistema)";
    }
    const AppDescriptor* app = AppRegistry::getInstance().findApp(id);
    if (app && !app->title.empty()) {
        return app->title;
    }
    return id;
}

void ShellConfigView::rebuildContent() {
    if (!m_container || !lv_obj_is_valid(m_container)) return;

    lv_obj_clean(m_container);

    const bool isEnglish = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    const auto& palette = ThemeEngine::getInstance().getPalette();
    const auto& shell = ShellLayoutManager::getInstance();
    const auto currentPolicy = UIManager::getInstance().getHeaderLayoutPolicy();

    // ------------------------------------------------------------------
    // 1. Modo de Barra del Sistema
    // ------------------------------------------------------------------
    {
        lv_obj_t* card = lv_obj_create(m_container);
        lv_obj_set_width(card, LV_PCT(100));
        lv_obj_set_height(card, LV_SIZE_CONTENT);
        DefaultTheme::applyRaisedCard(card, 14);
        lv_obj_set_style_pad_all(card, 14, 0);
        lv_obj_set_style_pad_row(card, 8, 0);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);

        lv_obj_t* hdr = lv_label_create(card);
        lv_label_set_text(hdr, isEnglish ? "System Bar Mode" : "Modo de Barra del Sistema");
        lv_obj_set_style_text_color(hdr, lv_color_hex(palette.textPrimary), 0);
        lv_obj_set_style_text_font(hdr, &lv_font_montserrat_16, 0);

        const HeaderLayoutPolicy policies[4] = {
            HeaderLayoutPolicy::Auto,
            HeaderLayoutPolicy::TopBar,
            HeaderLayoutPolicy::SideBarDocked,
            HeaderLayoutPolicy::SideBarOverlay
        };

        for (int i = 0; i < 4; ++i) {
            const HeaderLayoutPolicy pol = policies[i];
            const bool active = (pol == currentPolicy);

            lv_obj_t* btn = lv_button_create(card);
            lv_obj_set_width(btn, LV_PCT(100));
            lv_obj_set_height(btn, 42);
            DefaultTheme::applyButton(btn, 10);
            if (active) {
                lv_obj_set_style_border_color(btn, lv_color_hex(palette.accent), 0);
                lv_obj_set_style_border_width(btn, 2, 0);
            }
            lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_hor(btn, 12, 0);
            lv_obj_set_user_data(btn, reinterpret_cast<void*>(static_cast<uintptr_t>(pol)));
            lv_obj_add_event_cb(btn, policyBtnCb, LV_EVENT_CLICKED, this);

            lv_obj_t* lbl = lv_label_create(btn);
            lv_label_set_text(lbl, policyDisplayName(pol, isEnglish));
            lv_obj_set_style_text_color(lbl, lv_color_hex(active ? palette.accent : palette.textPrimary), 0);
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);

            lv_obj_t* ok = lv_label_create(btn);
            lv_label_set_text(ok, active ? LV_SYMBOL_OK : "");
            if (active) {
                lv_obj_set_style_text_color(ok, lv_color_hex(palette.accent), 0);
                lv_obj_set_style_text_font(ok, &lv_font_montserrat_14, 0);
            }
        }
    }

    // ------------------------------------------------------------------
    // 1b. Apariencia Global (Paleta / Tema y Estilo de Superficie)
    // ------------------------------------------------------------------
#if !defined(CONFIG_CBDOS_PROFILE_RED)
    {
        auto& te = ThemeEngine::getInstance();
        const auto curTheme = te.getCurrentTheme();
        const auto curSurface = te.getSurfaceStyle();

        lv_obj_t* card = lv_obj_create(m_container);
        lv_obj_set_width(card, LV_PCT(100));
        lv_obj_set_height(card, LV_SIZE_CONTENT);
        DefaultTheme::applyRaisedCard(card, 14);
        lv_obj_set_style_pad_all(card, 14, 0);
        lv_obj_set_style_pad_row(card, 10, 0);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);

        lv_obj_t* hdr = lv_label_create(card);
        lv_label_set_text(hdr, isEnglish ? "Global Appearance" : "Apariencia Global");
        lv_obj_set_style_text_color(hdr, lv_color_hex(palette.textPrimary), 0);
        lv_obj_set_style_text_font(hdr, &lv_font_montserrat_16, 0);

        lv_obj_t* themeLbl = lv_label_create(card);
        lv_label_set_text(themeLbl, isEnglish ? "Palette / Theme" : "Paleta / Tema");
        lv_obj_set_style_text_color(themeLbl, lv_color_hex(palette.textSecondary), 0);
        lv_obj_set_style_text_font(themeLbl, &lv_font_montserrat_12, 0);

        lv_obj_t* themeRow = lv_obj_create(card);
        lv_obj_remove_flag(themeRow, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_width(themeRow, LV_PCT(100));
        lv_obj_set_height(themeRow, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(themeRow, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(themeRow, 0, 0);
        lv_obj_set_style_pad_all(themeRow, 0, 0);
        lv_obj_set_style_pad_column(themeRow, 8, 0);
        lv_obj_set_style_pad_row(themeRow, 8, 0);
        lv_obj_set_flex_flow(themeRow, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_flex_align(themeRow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        const cbdos::theme::ThemeType themes[5] = {
            cbdos::theme::ThemeType::Cyberpunk,
            cbdos::theme::ThemeType::Matrix,
            cbdos::theme::ThemeType::SolarAmber,
            cbdos::theme::ThemeType::Graphite,
            cbdos::theme::ThemeType::Frosted
        };

        for (int i = 0; i < 5; ++i) {
            const auto t = themes[i];
            const bool active = (t == curTheme);
            const auto& tp = te.getPalette(t);

            lv_obj_t* btn = lv_button_create(themeRow);
            lv_obj_set_size(btn, LV_SIZE_CONTENT, 36);
            DefaultTheme::applyButton(btn, 10);
            lv_obj_set_style_pad_hor(btn, 12, 0);
            lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_column(btn, 6, 0);
            if (active) {
                lv_obj_set_style_border_color(btn, lv_color_hex(palette.accent), 0);
                lv_obj_set_style_border_width(btn, 2, 0);
            }
            lv_obj_set_user_data(btn, reinterpret_cast<void*>(static_cast<uintptr_t>(t)));
            lv_obj_add_event_cb(btn, themeBtnCb, LV_EVENT_CLICKED, this);

            lv_obj_t* swatch = lv_obj_create(btn);
            lv_obj_remove_flag(swatch, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_remove_flag(swatch, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_size(swatch, 12, 12);
            lv_obj_set_style_radius(swatch, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(swatch, lv_color_hex(tp.panel), 0);
            lv_obj_set_style_bg_opa(swatch, LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(swatch, 2, 0);
            lv_obj_set_style_border_color(swatch, lv_color_hex(tp.accent), 0);
            lv_obj_set_style_pad_all(swatch, 0, 0);

            lv_obj_t* lbl = lv_label_create(btn);
            lv_label_set_text(lbl, te.getThemeName(t));
            lv_obj_set_style_text_color(lbl, lv_color_hex(active ? palette.accent : palette.textPrimary), 0);
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
        }

        lv_obj_t* surfLbl = lv_label_create(card);
        lv_label_set_text(surfLbl, isEnglish ? "Surface Style" : "Estilo de Superficie");
        lv_obj_set_style_text_color(surfLbl, lv_color_hex(palette.textSecondary), 0);
        lv_obj_set_style_text_font(surfLbl, &lv_font_montserrat_12, 0);

        lv_obj_t* surfRow = lv_obj_create(card);
        lv_obj_remove_flag(surfRow, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_width(surfRow, LV_PCT(100));
        lv_obj_set_height(surfRow, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(surfRow, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(surfRow, 0, 0);
        lv_obj_set_style_pad_all(surfRow, 0, 0);
        lv_obj_set_style_pad_column(surfRow, 8, 0);
        lv_obj_set_flex_flow(surfRow, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(surfRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        const cbdos::theme::SurfaceStyle styles[3] = {
            cbdos::theme::SurfaceStyle::Translucent,
            cbdos::theme::SurfaceStyle::Frosted,
            cbdos::theme::SurfaceStyle::Solid
        };

        for (int i = 0; i < 3; ++i) {
            const auto st = styles[i];
            const bool active = (st == curSurface);

            lv_obj_t* btn = lv_button_create(surfRow);
            lv_obj_set_height(btn, 38);
            lv_obj_set_flex_grow(btn, 1);
            DefaultTheme::applyButton(btn, 10);
            if (active) {
                lv_obj_set_style_border_color(btn, lv_color_hex(palette.accent), 0);
                lv_obj_set_style_border_width(btn, 2, 0);
            }
            lv_obj_set_user_data(btn, reinterpret_cast<void*>(static_cast<uintptr_t>(st)));
            lv_obj_add_event_cb(btn, surfaceBtnCb, LV_EVENT_CLICKED, this);

            lv_obj_t* lbl = lv_label_create(btn);
            lv_label_set_text(lbl, surfaceDisplayName(st, isEnglish));
            lv_obj_set_style_text_color(lbl, lv_color_hex(active ? palette.accent : palette.textPrimary), 0);
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
            lv_obj_center(lbl);
        }
    }
#endif

    // ------------------------------------------------------------------
    // 2. Elementos de la Barra Lateral (Rail)
    // ------------------------------------------------------------------
    {
        m_railIds = shell.getRailEntries();

        lv_obj_t* card = lv_obj_create(m_container);
        lv_obj_set_width(card, LV_PCT(100));
        lv_obj_set_height(card, LV_SIZE_CONTENT);
        DefaultTheme::applyRaisedCard(card, 14);
        lv_obj_set_style_pad_all(card, 14, 0);
        lv_obj_set_style_pad_row(card, 8, 0);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);

        lv_obj_t* hdr = lv_label_create(card);
        lv_label_set_text(hdr, isEnglish ? "SideBar / Rail Items" : "Elementos de la Barra Lateral");
        lv_obj_set_style_text_color(hdr, lv_color_hex(palette.textPrimary), 0);
        lv_obj_set_style_text_font(hdr, &lv_font_montserrat_16, 0);

        for (size_t i = 0; i < m_railIds.size(); ++i) {
            lv_obj_t* row = lv_obj_create(card);
            lv_obj_set_size(row, LV_PCT(100), 42);
            lv_obj_set_style_bg_color(row, lv_color_hex(palette.bg), 0);
            lv_obj_set_style_bg_opa(row, LV_OPA_50, 0);
            lv_obj_set_style_border_width(row, 1, 0);
            lv_obj_set_style_border_color(row, lv_color_hex(palette.panelBorder), 0);
            lv_obj_set_style_radius(row, 10, 0);
            lv_obj_set_style_pad_hor(row, 10, 0);
            lv_obj_set_style_pad_ver(row, 0, 0);
            lv_obj_set_style_pad_column(row, 6, 0);
            lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

            lv_obj_t* lbl = lv_label_create(row);
            lv_label_set_text(lbl, resolveEntryLabel(m_railIds[i], isEnglish).c_str());
            lv_obj_set_flex_grow(lbl, 1);
            lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
            lv_obj_set_style_text_color(lbl, lv_color_hex(palette.textPrimary), 0);
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);

            // Subir
            lv_obj_t* btnUp = lv_button_create(row);
            lv_obj_set_size(btnUp, 32, 32);
            DefaultTheme::applyButton(btnUp, 8);
            lv_obj_set_user_data(btnUp, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
            lv_obj_add_event_cb(btnUp, railMoveUpCb, LV_EVENT_CLICKED, this);
            lv_obj_t* lu = lv_label_create(btnUp);
            lv_label_set_text(lu, LV_SYMBOL_UP);
            lv_obj_set_style_text_color(lu, lv_color_hex(palette.textPrimary), 0);
            lv_obj_set_style_text_font(lu, &lv_font_montserrat_12, 0);
            lv_obj_center(lu);

            // Bajar
            lv_obj_t* btnDown = lv_button_create(row);
            lv_obj_set_size(btnDown, 32, 32);
            DefaultTheme::applyButton(btnDown, 8);
            lv_obj_set_user_data(btnDown, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
            lv_obj_add_event_cb(btnDown, railMoveDownCb, LV_EVENT_CLICKED, this);
            lv_obj_t* ld = lv_label_create(btnDown);
            lv_label_set_text(ld, LV_SYMBOL_DOWN);
            lv_obj_set_style_text_color(ld, lv_color_hex(palette.textPrimary), 0);
            lv_obj_set_style_text_font(ld, &lv_font_montserrat_12, 0);
            lv_obj_center(ld);

            // Quitar
            lv_obj_t* btnDel = lv_button_create(row);
            lv_obj_set_size(btnDel, 32, 32);
            DefaultTheme::applyButton(btnDel, 8);
            lv_obj_set_user_data(btnDel, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
            lv_obj_add_event_cb(btnDel, railRemoveCb, LV_EVENT_CLICKED, this);
            lv_obj_t* lx = lv_label_create(btnDel);
            lv_label_set_text(lx, LV_SYMBOL_CLOSE);
            lv_obj_set_style_text_color(lx, lv_color_hex(palette.error), 0);
            lv_obj_set_style_text_font(lx, &lv_font_montserrat_12, 0);
            lv_obj_center(lx);
        }

        lv_obj_t* btnAdd = lv_button_create(card);
        lv_obj_set_width(btnAdd, LV_PCT(100));
        lv_obj_set_height(btnAdd, 40);
        DefaultTheme::applyButton(btnAdd, 10);
        lv_obj_add_event_cb(btnAdd, railAddBtnCb, LV_EVENT_CLICKED, this);
        lv_obj_t* la = lv_label_create(btnAdd);
        lv_label_set_text(la, isEnglish ? LV_SYMBOL_PLUS " Add to Rail" : LV_SYMBOL_PLUS " Anadir al Rail");
        lv_obj_set_style_text_color(la, lv_color_hex(palette.accent), 0);
        lv_obj_set_style_text_font(la, &lv_font_montserrat_14, 0);
        lv_obj_center(la);
    }

    // ------------------------------------------------------------------
    // 3. Apps en el Dashboard (Escritorio)
    // ------------------------------------------------------------------
    {
        m_dashIds = shell.getDashboardApps();

        lv_obj_t* card = lv_obj_create(m_container);
        lv_obj_set_width(card, LV_PCT(100));
        lv_obj_set_height(card, LV_SIZE_CONTENT);
        DefaultTheme::applyRaisedCard(card, 14);
        lv_obj_set_style_pad_all(card, 14, 0);
        lv_obj_set_style_pad_row(card, 8, 0);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);

        lv_obj_t* hdr = lv_label_create(card);
        lv_label_set_text(hdr, isEnglish ? "Dashboard Apps" : "Apps en el Dashboard");
        lv_obj_set_style_text_color(hdr, lv_color_hex(palette.textPrimary), 0);
        lv_obj_set_style_text_font(hdr, &lv_font_montserrat_16, 0);

        if (m_dashIds.empty()) {
            lv_obj_t* emptyLbl = lv_label_create(card);
            lv_label_set_text(emptyLbl, isEnglish ? "No pinned apps" : "Sin apps fijadas");
            lv_obj_set_style_text_color(emptyLbl, lv_color_hex(palette.textSecondary), 0);
            lv_obj_set_style_text_font(emptyLbl, &lv_font_montserrat_12, 0);
        }

        for (size_t i = 0; i < m_dashIds.size(); ++i) {
            lv_obj_t* row = lv_obj_create(card);
            lv_obj_set_size(row, LV_PCT(100), 42);
            lv_obj_set_style_bg_color(row, lv_color_hex(palette.bg), 0);
            lv_obj_set_style_bg_opa(row, LV_OPA_50, 0);
            lv_obj_set_style_border_width(row, 1, 0);
            lv_obj_set_style_border_color(row, lv_color_hex(palette.panelBorder), 0);
            lv_obj_set_style_radius(row, 10, 0);
            lv_obj_set_style_pad_hor(row, 10, 0);
            lv_obj_set_style_pad_ver(row, 0, 0);
            lv_obj_set_style_pad_column(row, 6, 0);
            lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

            lv_obj_t* lbl = lv_label_create(row);
            lv_label_set_text(lbl, resolveEntryLabel(m_dashIds[i], isEnglish).c_str());
            lv_obj_set_flex_grow(lbl, 1);
            lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
            lv_obj_set_style_text_color(lbl, lv_color_hex(palette.textPrimary), 0);
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);

            lv_obj_t* btnUp = lv_button_create(row);
            lv_obj_set_size(btnUp, 32, 32);
            DefaultTheme::applyButton(btnUp, 8);
            lv_obj_set_user_data(btnUp, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
            lv_obj_add_event_cb(btnUp, dashMoveUpCb, LV_EVENT_CLICKED, this);
            lv_obj_t* lu = lv_label_create(btnUp);
            lv_label_set_text(lu, LV_SYMBOL_UP);
            lv_obj_set_style_text_color(lu, lv_color_hex(palette.textPrimary), 0);
            lv_obj_set_style_text_font(lu, &lv_font_montserrat_12, 0);
            lv_obj_center(lu);

            lv_obj_t* btnDown = lv_button_create(row);
            lv_obj_set_size(btnDown, 32, 32);
            DefaultTheme::applyButton(btnDown, 8);
            lv_obj_set_user_data(btnDown, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
            lv_obj_add_event_cb(btnDown, dashMoveDownCb, LV_EVENT_CLICKED, this);
            lv_obj_t* ld = lv_label_create(btnDown);
            lv_label_set_text(ld, LV_SYMBOL_DOWN);
            lv_obj_set_style_text_color(ld, lv_color_hex(palette.textPrimary), 0);
            lv_obj_set_style_text_font(ld, &lv_font_montserrat_12, 0);
            lv_obj_center(ld);

            lv_obj_t* btnDel = lv_button_create(row);
            lv_obj_set_size(btnDel, 32, 32);
            DefaultTheme::applyButton(btnDel, 8);
            lv_obj_set_user_data(btnDel, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
            lv_obj_add_event_cb(btnDel, dashRemoveCb, LV_EVENT_CLICKED, this);
            lv_obj_t* lx = lv_label_create(btnDel);
            lv_label_set_text(lx, LV_SYMBOL_CLOSE);
            lv_obj_set_style_text_color(lx, lv_color_hex(palette.error), 0);
            lv_obj_set_style_text_font(lx, &lv_font_montserrat_12, 0);
            lv_obj_center(lx);
        }

        lv_obj_t* btnAdd = lv_button_create(card);
        lv_obj_set_width(btnAdd, LV_PCT(100));
        lv_obj_set_height(btnAdd, 40);
        DefaultTheme::applyButton(btnAdd, 10);
        lv_obj_add_event_cb(btnAdd, dashAddBtnCb, LV_EVENT_CLICKED, this);
        lv_obj_t* la = lv_label_create(btnAdd);
        lv_label_set_text(la, isEnglish ? LV_SYMBOL_PLUS " Add to Dashboard" : LV_SYMBOL_PLUS " Anadir al Dashboard");
        lv_obj_set_style_text_color(la, lv_color_hex(palette.accent), 0);
        lv_obj_set_style_text_font(la, &lv_font_montserrat_14, 0);
        lv_obj_center(la);
    }

    // ------------------------------------------------------------------
    // 4. Restaurar valores por defecto del Shell
    // ------------------------------------------------------------------
    {
        lv_obj_t* btnReset = lv_button_create(m_container);
        lv_obj_set_width(btnReset, LV_PCT(100));
        lv_obj_set_height(btnReset, 46);
        DefaultTheme::applyButton(btnReset, 12);
        lv_obj_add_event_cb(btnReset, resetBtnCb, LV_EVENT_CLICKED, this);
        lv_obj_t* lr = lv_label_create(btnReset);
        lv_label_set_text(lr, isEnglish
            ? LV_SYMBOL_REFRESH " Restore Default Shell"
            : LV_SYMBOL_REFRESH " Restaurar Shell por defecto");
        lv_obj_set_style_text_color(lr, lv_color_hex(palette.warning), 0);
        lv_obj_set_style_text_font(lr, &lv_font_montserrat_14, 0);
        lv_obj_center(lr);
    }
}

void ShellConfigView::showAddPicker(bool forRail) {
    hideAddPicker();
    m_pickerForRail = forRail;
    m_pickerIds.clear();

    const bool isEnglish = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    const auto metrics = UiMetrics::current();
    const auto& palette = ThemeEngine::getInstance().getPalette();
    const auto& shell = ShellLayoutManager::getInstance();

    if (forRail) {
        const char* sysIds[3] = {
            ShellLayoutManager::RAIL_SYS_HOME,
            ShellLayoutManager::RAIL_SYS_APPS,
            ShellLayoutManager::RAIL_SYS_SETTINGS
        };
        for (int i = 0; i < 3; ++i) {
#if CBDOS_FEATURE_KIOSK_LOCK
            if (i == 2) continue;
#endif
            if (!shell.isInRail(sysIds[i])) {
                m_pickerIds.emplace_back(sysIds[i]);
            }
        }
        for (const auto& app : AppRegistry::getInstance().getVisibleApps()) {
            if (!shell.isInRail(app.id)) {
                m_pickerIds.push_back(app.id);
            }
        }
    } else {
        for (const auto& app : AppRegistry::getInstance().getVisibleApps()) {
            if (!shell.isInDashboard(app.id)) {
                m_pickerIds.push_back(app.id);
            }
        }
    }

    m_pickerMask = lv_obj_create(lv_layer_top());
    lv_obj_remove_flag(m_pickerMask, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(m_pickerMask, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(m_pickerMask, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(m_pickerMask, 0, 0);
    lv_obj_set_style_bg_color(m_pickerMask, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(m_pickerMask, LV_OPA_70, 0);
    lv_obj_set_style_border_width(m_pickerMask, 0, 0);
    lv_obj_set_style_pad_all(m_pickerMask, 12, 0);
    lv_obj_add_event_cb(m_pickerMask, pickerBackdropCb, LV_EVENT_CLICKED, this);

    lv_obj_t* card = lv_obj_create(m_pickerMask);
    applyAdaptiveModalSize(card, metrics, 400, 480);
    DefaultTheme::applyRaisedCard(card, 16);
    lv_obj_center(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(card, 14, 0);
    lv_obj_set_style_pad_row(card, 8, 0);

    lv_obj_t* title = lv_label_create(card);
    lv_label_set_text(title, forRail
        ? (isEnglish ? "Add to Rail" : "Anadir al Rail")
        : (isEnglish ? "Add to Dashboard" : "Anadir al Dashboard"));
    lv_obj_set_style_text_color(title, lv_color_hex(palette.textPrimary), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);

    lv_obj_t* list = lv_obj_create(card);
    lv_obj_set_width(list, LV_PCT(100));
    lv_obj_set_height(list, std::min<int32_t>(300, std::max<int32_t>(140, metrics.height - 200)));
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_all(list, 0, 0);
    lv_obj_set_style_pad_row(list, 6, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    if (m_pickerIds.empty()) {
        lv_obj_t* empty = lv_label_create(list);
        lv_label_set_text(empty, isEnglish ? "All items are already added" : "Todos los elementos ya estan anadidos");
        lv_obj_set_style_text_color(empty, lv_color_hex(palette.textSecondary), 0);
        lv_obj_set_style_text_font(empty, &lv_font_montserrat_12, 0);
    } else {
        for (size_t i = 0; i < m_pickerIds.size(); ++i) {
            lv_obj_t* btn = lv_button_create(list);
            lv_obj_set_size(btn, LV_PCT(100), 40);
            DefaultTheme::applyButton(btn, 10);
            lv_obj_set_user_data(btn, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
            lv_obj_add_event_cb(btn, pickerItemCb, LV_EVENT_CLICKED, this);

            lv_obj_t* lbl = lv_label_create(btn);
            lv_label_set_text(lbl, resolveEntryLabel(m_pickerIds[i], isEnglish).c_str());
            lv_obj_set_style_text_color(lbl, lv_color_hex(palette.textPrimary), 0);
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
            lv_obj_center(lbl);
        }
    }

    lv_obj_t* btnClose = lv_button_create(card);
    lv_obj_set_size(btnClose, LV_PCT(100), 38);
    DefaultTheme::applyButton(btnClose, 10);
    lv_obj_add_event_cb(btnClose, pickerCloseCb, LV_EVENT_CLICKED, this);
    lv_obj_t* lc = lv_label_create(btnClose);
    lv_label_set_text(lc, isEnglish ? "Close" : "Cerrar");
    lv_obj_set_style_text_color(lc, lv_color_hex(palette.textSecondary), 0);
    lv_obj_set_style_text_font(lc, &lv_font_montserrat_14, 0);
    lv_obj_center(lc);
}

void ShellConfigView::hideAddPicker() {
    if (m_pickerMask && lv_obj_is_valid(m_pickerMask)) {
        lv_obj_delete_async(m_pickerMask);
        m_pickerMask = nullptr;
    }
}

void ShellConfigView::policyBtnCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !btn) return;

    auto raw = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));
    HeaderLayoutPolicy next = (raw <= 3) ? static_cast<HeaderLayoutPolicy>(raw) : HeaderLayoutPolicy::Auto;
    UIManager::getInstance().setHeaderLayoutPolicy(next);

    const bool isEnglish = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    UIManager::showToast(policyDisplayName(next, isEnglish), 1800);
    self->rebuildContent();
}

void ShellConfigView::themeBtnCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !btn) return;

    auto raw = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));
    auto next = (raw <= 4) ? static_cast<cbdos::theme::ThemeType>(raw) : cbdos::theme::ThemeType::Cyberpunk;

    ConfigManager::getInstance().setThemeId(themeTypeToId(next));
    ThemeEngine::getInstance().setTheme(next);
    UIManager::showToast(ThemeEngine::getInstance().getThemeName(next), 1500);
    self->rebuildContent();
}

void ShellConfigView::surfaceBtnCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !btn) return;

    auto raw = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));
    auto next = (raw <= 2) ? static_cast<cbdos::theme::SurfaceStyle>(raw) : cbdos::theme::SurfaceStyle::Translucent;

    ConfigManager::getInstance().setSurfaceStyle(static_cast<uint8_t>(next));
    ThemeEngine::getInstance().setSurfaceStyle(next);
    const bool isEnglish = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    UIManager::showToast(surfaceDisplayName(next, isEnglish), 1500);
    self->rebuildContent();
}

void ShellConfigView::railMoveUpCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !btn) return;
    size_t idx = static_cast<size_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));
    if (idx < self->m_railIds.size() && ShellLayoutManager::getInstance().moveRailEntry(self->m_railIds[idx], -1)) {
        self->rebuildContent();
    }
}

void ShellConfigView::railMoveDownCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !btn) return;
    size_t idx = static_cast<size_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));
    if (idx < self->m_railIds.size() && ShellLayoutManager::getInstance().moveRailEntry(self->m_railIds[idx], +1)) {
        self->rebuildContent();
    }
}

void ShellConfigView::railRemoveCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !btn) return;
    size_t idx = static_cast<size_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));
    if (idx >= self->m_railIds.size()) return;

    auto& shell = ShellLayoutManager::getInstance();
    if (shell.getRailEntries().size() <= 1) {
        const bool isEnglish = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
        UIManager::showToast(isEnglish ? "Rail needs at least 1 item" : "El rail necesita al menos 1 elemento");
        return;
    }
    shell.toggleRailEntry(self->m_railIds[idx]);
    self->rebuildContent();
}

void ShellConfigView::railAddBtnCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    if (self) self->showAddPicker(true);
}

void ShellConfigView::dashMoveUpCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !btn) return;
    size_t idx = static_cast<size_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));
    if (idx < self->m_dashIds.size() && ShellLayoutManager::getInstance().moveDashboardApp(self->m_dashIds[idx], -1)) {
        self->rebuildContent();
    }
}

void ShellConfigView::dashMoveDownCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !btn) return;
    size_t idx = static_cast<size_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));
    if (idx < self->m_dashIds.size() && ShellLayoutManager::getInstance().moveDashboardApp(self->m_dashIds[idx], +1)) {
        self->rebuildContent();
    }
}

void ShellConfigView::dashRemoveCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !btn) return;
    size_t idx = static_cast<size_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));
    if (idx < self->m_dashIds.size()) {
        ShellLayoutManager::getInstance().toggleDashboardApp(self->m_dashIds[idx]);
        self->rebuildContent();
    }
}

void ShellConfigView::dashAddBtnCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    if (self) self->showAddPicker(false);
}

void ShellConfigView::resetBtnCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    if (!self) return;
    ShellLayoutManager::getInstance().resetDefaults();
    const bool isEnglish = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    UIManager::showToast(isEnglish ? "Shell reset to defaults" : "Shell restaurado por defecto");
    self->rebuildContent();
}

void ShellConfigView::pickerBackdropCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    if (self && lv_event_get_target(e) == self->m_pickerMask) {
        self->hideAddPicker();
    }
}

void ShellConfigView::pickerItemCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !btn) return;

    size_t idx = static_cast<size_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));
    if (idx >= self->m_pickerIds.size()) return;

    const std::string chosenId = self->m_pickerIds[idx];
    const bool isEnglish = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (self->m_pickerForRail) {
        ShellLayoutManager::getInstance().toggleRailEntry(chosenId);
        UIManager::showToast(isEnglish ? "Added to Rail" : "Anadido al Rail");
    } else {
        ShellLayoutManager::getInstance().toggleDashboardApp(chosenId);
        UIManager::showToast(isEnglish ? "Added to Dashboard" : "Anadido al Dashboard");
    }

    self->hideAddPicker();
    self->rebuildContent();
}

void ShellConfigView::pickerCloseCb(lv_event_t* e) {
    auto* self = static_cast<ShellConfigView*>(lv_event_get_user_data(e));
    if (self) self->hideAddPicker();
}

} // namespace ui
} // namespace cbdos
