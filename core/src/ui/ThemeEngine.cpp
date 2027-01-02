#include "ThemeEngine.hpp"
#include "cbdos/system.hpp"
#include "cbdos_build_profile.h"

namespace cbdos {

namespace theme {

static const ThemePalette PALETTE_CYBERPUNK = {
    .bg = 0x0A0E17,
    .panel = 0x141C2B,
    .panelBorder = 0x233247,
    .primary = 0x00E5FF,
    .secondary = 0xFF2A6D,
    .accent = 0x00E5FF,
    .textPrimary = 0xFFFFFF,
    .textSecondary = 0x8A99AD,
    .success = 0x00FF88,
    .warning = 0xFFB800,
    .error = 0xFF3366
};

static const ThemePalette PALETTE_MATRIX = {
    .bg = 0x000000,
    .panel = 0x051508,
    .panelBorder = 0x008F11,
    .primary = 0x00FF41,
    .secondary = 0x008F11,
    .accent = 0x00FF41,
    .textPrimary = 0x00FF41,
    .textSecondary = 0x00A82D,
    .success = 0x00FF41,
    .warning = 0xADFF2F,
    .error = 0xFF3333
};

static const ThemePalette PALETTE_SOLAR_AMBER = {
    .bg = 0x100C08,
    .panel = 0x1E1710,
    .panelBorder = 0x3D2E20,
    .primary = 0xFFB000,
    .secondary = 0xD48800,
    .accent = 0xFFB000,
    .textPrimary = 0xFFD280,
    .textSecondary = 0xB38640,
    .success = 0x76E05B,
    .warning = 0xFFB000,
    .error = 0xFF4422
};

static const ThemePalette PALETTE_GRAPHITE = {
    .bg = 0x0F1115,
    .panel = 0x1A1D24,
    .panelBorder = 0x2F3542,
    .primary = 0x38BDF8,
    .secondary = 0x818CF8,
    .accent = 0x38BDF8,
    .textPrimary = 0xF8FAFC,
    .textSecondary = 0x94A3B8,
    .success = 0x22C55E,
    .warning = 0xF59E0B,
    .error = 0xEF4444
};

static const ThemePalette PALETTE_FROSTED = {
    .bg = 0xDCE6F2,
    .panel = 0xF4F8FC,
    .panelBorder = 0xB8C7D9,
    .primary = 0x0284C7,
    .secondary = 0x6366F1,
    .accent = 0x0284C7,
    .textPrimary = 0x0F172A,
    .textSecondary = 0x475569,
    .success = 0x15803D,
    .warning = 0xD97706,
    .error = 0xDC2626
};

ThemeType getCurrentTheme() {
    return ui::ThemeEngine::getInstance().getCurrentTheme();
}

void setTheme(ThemeType theme) {
    ui::ThemeEngine::getInstance().setTheme(theme);
}

const ThemePalette& getPalette() {
    return ui::ThemeEngine::getInstance().getPalette();
}

const ThemePalette& getPalette(ThemeType theme) {
    return ui::ThemeEngine::getInstance().getPalette(theme);
}

const char* getThemeName(ThemeType theme) {
    return ui::ThemeEngine::getInstance().getThemeName(theme);
}

bool isLightTheme(ThemeType theme) {
    return theme == ThemeType::Frosted;
}

SurfaceStyle getSurfaceStyle() {
    return ui::ThemeEngine::getInstance().getSurfaceStyle();
}

void setSurfaceStyle(SurfaceStyle style) {
    ui::ThemeEngine::getInstance().setSurfaceStyle(style);
}

const char* getSurfaceStyleName(SurfaceStyle style) {
    return ui::ThemeEngine::getInstance().getSurfaceStyleName(style);
}

} // namespace theme

namespace ui {

ThemeEngine& ThemeEngine::getInstance() {
    static ThemeEngine instance;
    return instance;
}

ThemeEngine::ThemeEngine()
#if defined(CONFIG_CBDOS_PROFILE_RED)
    : m_currentTheme(cbdos::theme::ThemeType::Matrix),
      m_surfaceStyle(cbdos::theme::SurfaceStyle::Solid) {
#else
    : m_currentTheme(cbdos::theme::ThemeType::Cyberpunk),
      m_surfaceStyle(cbdos::theme::SurfaceStyle::Translucent) {
#endif
}

void ThemeEngine::init() {
#if defined(CONFIG_CBDOS_PROFILE_RED)
    m_currentTheme = cbdos::theme::ThemeType::Matrix;
    m_surfaceStyle = cbdos::theme::SurfaceStyle::Solid;
#else
    m_currentTheme = cbdos::theme::ThemeType::Cyberpunk;
    m_surfaceStyle = cbdos::theme::SurfaceStyle::Translucent;
#endif
}

void ThemeEngine::setTheme(cbdos::theme::ThemeType theme) {
    if (m_currentTheme == theme) return;
    m_currentTheme = theme;
    
    const auto& palette = getPalette(theme);
    for (auto& cb : m_callbacks) {
        if (cb) {
            cb(m_currentTheme, palette);
        }
    }
}

void ThemeEngine::setSurfaceStyle(cbdos::theme::SurfaceStyle style) {
    if (m_surfaceStyle == style) return;
    m_surfaceStyle = style;

    const auto& palette = getPalette(m_currentTheme);
    for (auto& cb : m_callbacks) {
        if (cb) {
            cb(m_currentTheme, palette);
        }
    }
}

cbdos::theme::SurfaceStyle ThemeEngine::getSurfaceStyle() const {
    return m_surfaceStyle;
}

const char* ThemeEngine::getSurfaceStyleName(cbdos::theme::SurfaceStyle style) const {
    switch (style) {
        case cbdos::theme::SurfaceStyle::Frosted:
            return "Frosted";
        case cbdos::theme::SurfaceStyle::Solid:
            return "Solid";
        case cbdos::theme::SurfaceStyle::Translucent:
        default:
            return "Translucent";
    }
}

bool ThemeEngine::isLightTheme() const {
    return cbdos::theme::isLightTheme(m_currentTheme);
}

lv_opa_t ThemeEngine::panelOpa() const {
    switch (m_surfaceStyle) {
        case cbdos::theme::SurfaceStyle::Solid:
            return LV_OPA_COVER;
        case cbdos::theme::SurfaceStyle::Frosted:
            return LV_OPA_80;
        case cbdos::theme::SurfaceStyle::Translucent:
        default:
            return LV_OPA_70;
    }
}

lv_opa_t ThemeEngine::sunkenOpa() const {
    switch (m_surfaceStyle) {
        case cbdos::theme::SurfaceStyle::Solid:
            return LV_OPA_COVER;
        case cbdos::theme::SurfaceStyle::Frosted:
            return LV_OPA_70;
        case cbdos::theme::SurfaceStyle::Translucent:
        default:
            return LV_OPA_60;
    }
}

lv_opa_t ThemeEngine::barOpa(bool isOverlay) const {
    switch (m_surfaceStyle) {
        case cbdos::theme::SurfaceStyle::Solid:
            return LV_OPA_COVER;
        case cbdos::theme::SurfaceStyle::Frosted:
            return isOverlay ? LV_OPA_90 : LV_OPA_80;
        case cbdos::theme::SurfaceStyle::Translucent:
        default:
            return isOverlay ? LV_OPA_90 : LV_OPA_70;
    }
}

lv_color_t ThemeEngine::colorButtonPressed() const {
    if (isLightTheme()) {
        return lv_color_hex(0xDCE5F0);
    }
    return lv_color_hex(getPalette().panelBorder);
}

lv_color_t ThemeEngine::colorSunkenBg() const {
    if (isLightTheme()) {
        return lv_color_hex(0xE2E8F0);
    }
    return lv_color_hex(getPalette().bg);
}

cbdos::theme::ThemeType ThemeEngine::getCurrentTheme() const {
    return m_currentTheme;
}

const cbdos::theme::ThemePalette& ThemeEngine::getPalette() const {
    return getPalette(m_currentTheme);
}

const cbdos::theme::ThemePalette& ThemeEngine::getPalette(cbdos::theme::ThemeType theme) const {
    switch (theme) {
        case cbdos::theme::ThemeType::Matrix:
            return cbdos::theme::PALETTE_MATRIX;
        case cbdos::theme::ThemeType::SolarAmber:
            return cbdos::theme::PALETTE_SOLAR_AMBER;
        case cbdos::theme::ThemeType::Graphite:
            return cbdos::theme::PALETTE_GRAPHITE;
        case cbdos::theme::ThemeType::Frosted:
            return cbdos::theme::PALETTE_FROSTED;
        case cbdos::theme::ThemeType::Cyberpunk:
        default:
            return cbdos::theme::PALETTE_CYBERPUNK;
    }
}

const char* ThemeEngine::getThemeName(cbdos::theme::ThemeType theme) const {
    switch (theme) {
        case cbdos::theme::ThemeType::Cyberpunk:
            return "Cyberpunk Neon";
        case cbdos::theme::ThemeType::Matrix:
            return "Matrix Terminal";
        case cbdos::theme::ThemeType::SolarAmber:
            return "Solar Amber";
        case cbdos::theme::ThemeType::Graphite:
            return "Graphite";
        case cbdos::theme::ThemeType::Frosted:
            return "Frosted";
        default:
            return "Unknown";
    }
}

void ThemeEngine::registerCallback(ThemeChangeCallback callback) {
    m_callbacks.push_back(callback);
}

} // namespace ui
} // namespace cbdos
