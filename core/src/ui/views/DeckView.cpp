#include "DeckView.hpp"
#include "../UIManager.hpp"
#include "../modals/UsbModal.hpp"
#include "../themes/DefaultTheme.h"
#include "cbdos/hid.hpp"
#include "cbdos/usb_manager.hpp"
#include <cstdio>

namespace cbdos {
namespace ui {

namespace {

constexpr size_t kGridCols = 3;
constexpr size_t kGridSize = 9;

struct DeckAction {
    const char* label;
    const char* hint;
    uint8_t key;
    uint8_t mod;
    uint32_t color;
};

struct DeckProfile {
    const char* name;
    DeckAction items[kGridSize];
};

using namespace cbdos::hid;

static const DeckProfile kProfiles[] = {
    {
        "Ubuntu",
        {
            {"Terminal",  "Ctrl+Alt+T", keycode::KEY_T,           (uint8_t)(MOD_LCTRL | MOD_LALT), 0x4CAF50},
            {"Apps",      "Super+A",    keycode::KEY_A,           MOD_LGUI,                        0x2196F3},
            {"Bloquear",  "Super+L",    keycode::KEY_L,           MOD_LGUI,                        0xF44336},
            {"Copiar",    "Ctrl+C",     keycode::KEY_C,           MOD_LCTRL,                       0x3F51B5},
            {"Pegar",     "Ctrl+V",     keycode::KEY_V,           MOD_LCTRL,                       0x009688},
            {"Deshacer",  "Ctrl+Z",     keycode::KEY_Z,           MOD_LCTRL,                       0xFF9800},
            {"Captura",   "PrtScr",     keycode::KEY_PRINTSCREEN, MOD_NONE,                        0x9C27B0},
            {"Ventanas",  "Alt+Tab",    keycode::KEY_TAB,         MOD_LALT,                        0x00BCD4},
            {"Cerrar",    "Alt+F4",     keycode::KEY_F4,          MOD_LALT,                        0x607D8B},
        }
    },
    {
        "Windows",
        {
            {"Ejecutar",   "Win+R",        keycode::KEY_R,      MOD_LGUI,                         0x2196F3},
            {"Archivos",   "Win+E",        keycode::KEY_E,      MOD_LGUI,                         0x3F51B5},
            {"Bloquear",   "Win+L",        keycode::KEY_L,      MOD_LGUI,                         0xF44336},
            {"Copiar",     "Ctrl+C",       keycode::KEY_C,      MOD_LCTRL,                        0x009688},
            {"Pegar",      "Ctrl+V",       keycode::KEY_V,      MOD_LCTRL,                        0x4CAF50},
            {"Deshacer",   "Ctrl+Z",       keycode::KEY_Z,      MOD_LCTRL,                        0xFF9800},
            {"Escritorio", "Win+D",        keycode::KEY_D,      MOD_LGUI,                         0x00BCD4},
            {"Task Mgr",   "Ctrl+Shf+Esc", keycode::KEY_ESCAPE, (uint8_t)(MOD_LCTRL | MOD_LSHIFT), 0x9C27B0},
            {"Cerrar",     "Alt+F4",       keycode::KEY_F4,     MOD_LALT,                         0x607D8B},
        }
    },
    {
        "OBS / F13+",
        {
            {"Escena 1", "F13", keycode::KEY_F13,    MOD_NONE, 0x2196F3},
            {"Escena 2", "F14", keycode::KEY_F14,    MOD_NONE, 0x3F51B5},
            {"Mute Mic", "F15", keycode::KEY_F15,    MOD_NONE, 0xF44336},
            {"Clip",     "F16", keycode::KEY_F16,    MOD_NONE, 0x4CAF50},
            {"BRB",      "F17", keycode::KEY_F17,    MOD_NONE, 0xFF9800},
            {"Escena 6", "F18", keycode::KEY_F18,    MOD_NONE, 0x9C27B0},
            {"Macro 19", "F19", keycode::KEY_F19,    MOD_NONE, 0x00BCD4},
            {"Macro 20", "F20", keycode::KEY_F20,    MOD_NONE, 0x009688},
            {"ESC",      "Esc", keycode::KEY_ESCAPE, MOD_NONE, 0x607D8B},
        }
    },
};

constexpr size_t kProfileCount = sizeof(kProfiles) / sizeof(kProfiles[0]);

const char* usbModeName(cbdos::usb::UsbMode mode) {
    switch (mode) {
        case cbdos::usb::UsbMode::Host: return "HOST";
        case cbdos::usb::UsbMode::Fido: return "FIDO2";
        case cbdos::usb::UsbMode::Cdc:  return "CDC";
        case cbdos::usb::UsbMode::Hid:  return "HID";
    }
    return "USB";
}

}  // namespace

DeckView::DeckView() : BaseView("Deck") {}

bool DeckView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;
    UIManager::getInstance().getHeaderBar().setTitle("Deck");
    UIManager::getInstance().getHeaderBar().showWifi(false);

    // Offline-First: no arranca en boot, pero si estamos en modo HID se activa
    // automáticamente al abrir el Deck sin switch manual.
    if (cbdos::usb::UsbManager::getInstance().getBootMode() == cbdos::usb::UsbMode::Hid) {
        cbdos::hid::enable();
    }

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_radius(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 6, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_container, 6, 0);
    DefaultTheme::disableScroll(m_container);

    buildStatusBar(m_container);
    buildProfileBar(m_container);
    buildGrid(m_container);
    updateProfileStyles();
    refreshStatus();

    m_timer = lv_timer_create(statusTimerCb, 500, this);
    return true;
}

void DeckView::onDestroy() {
    if (m_timer) {
        lv_timer_delete(m_timer);
        m_timer = nullptr;
    }
    m_statusLabel = nullptr;
    m_modeBtn = nullptr;
    m_profileRow = nullptr;
    m_grid = nullptr;
    BaseView::onDestroy();
}

void DeckView::onShow() { BaseView::onShow(); }
void DeckView::onHide() { BaseView::onHide(); }

void DeckView::onThemeChanged(cbdos::theme::ThemeType, const cbdos::theme::ThemePalette&) {}

void DeckView::buildStatusBar(lv_obj_t* parent) {
    lv_obj_t* row = lv_obj_create(parent);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    DefaultTheme::applySunkenCard(row, 10);
    lv_obj_set_style_pad_all(row, 8, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(row);

    lv_obj_t* lbl = lv_label_create(row);
    lv_label_set_text(lbl, "DECK HID");
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);

    m_statusLabel = lv_label_create(row);
    lv_label_set_text(m_statusLabel, "...");
    lv_obj_set_style_text_font(m_statusLabel, &lv_font_montserrat_12, 0);

    if (cbdos::usb::UsbManager::getInstance().getBootMode() != cbdos::usb::UsbMode::Hid) {
        m_modeBtn = lv_button_create(row);
        DefaultTheme::applyButton(m_modeBtn, 8);
        lv_obj_set_style_pad_hor(m_modeBtn, 10, 0);
        lv_obj_set_style_pad_ver(m_modeBtn, 4, 0);
        lv_obj_t* bl = lv_label_create(m_modeBtn);
        lv_label_set_text(bl, "Modo USB");
        lv_obj_set_style_text_font(bl, &lv_font_montserrat_12, 0);
        lv_obj_center(bl);
        lv_obj_add_event_cb(m_modeBtn, openUsbModalCb, LV_EVENT_CLICKED, this);
    }
}

void DeckView::buildProfileBar(lv_obj_t* parent) {
    m_profileRow = lv_obj_create(parent);
    lv_obj_set_size(m_profileRow, LV_PCT(100), LV_SIZE_CONTENT);
    DefaultTheme::applySunkenCard(m_profileRow, 10);
    lv_obj_set_style_pad_all(m_profileRow, 4, 0);
    lv_obj_set_flex_flow(m_profileRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(m_profileRow, 6, 0);
    DefaultTheme::disableScroll(m_profileRow);

    for (size_t i = 0; i < kProfileCount; i++) {
        lv_obj_t* btn = lv_button_create(m_profileRow);
        lv_obj_set_flex_grow(btn, 1);
        lv_obj_set_height(btn, 34);
        lv_obj_set_style_radius(btn, 8, 0);
        lv_obj_set_user_data(btn, (void*)(uintptr_t)i);
        lv_obj_add_event_cb(btn, profileBtnCb, LV_EVENT_CLICKED, this);

        lv_obj_t* l = lv_label_create(btn);
        lv_label_set_text(l, kProfiles[i].name);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
        lv_obj_center(l);
    }
}

void DeckView::updateProfileStyles() {
    if (!m_profileRow || !lv_obj_is_valid(m_profileRow)) return;
    uint32_t count = lv_obj_get_child_count(m_profileRow);
    for (uint32_t i = 0; i < count; i++) {
        lv_obj_t* btn = lv_obj_get_child(m_profileRow, i);
        if (!btn) continue;
        bool active = (i == m_activeProfile);
        if (active) {
            lv_obj_set_style_bg_color(btn, DefaultTheme::getPrimaryAccent(), 0);
            lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(btn, 0, 0);
        } else {
            lv_obj_set_style_bg_color(btn, lv_color_hex(0x000000), 0);
            lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(btn, 1, 0);
            lv_obj_set_style_border_color(btn, lv_color_hex(0x475569), 0);
        }
        lv_obj_t* l = lv_obj_get_child(btn, 0);
        if (l) {
            lv_obj_set_style_text_color(l, active ? lv_color_white() : DefaultTheme::getTextColor(), 0);
        }
    }
}

void DeckView::buildGrid(lv_obj_t* parent) {
    static int32_t col_dsc[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static int32_t row_dsc[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};

    m_grid = lv_obj_create(parent);
    lv_obj_set_size(m_grid, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_grow(m_grid, 1);
    lv_obj_set_style_bg_opa(m_grid, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_grid, 0, 0);
    lv_obj_set_style_pad_all(m_grid, 4, 0);
    lv_obj_set_style_pad_row(m_grid, 8, 0);
    lv_obj_set_style_pad_column(m_grid, 8, 0);
    lv_obj_set_layout(m_grid, LV_LAYOUT_GRID);
    lv_obj_set_grid_dsc_array(m_grid, col_dsc, row_dsc);
    DefaultTheme::disableScroll(m_grid);

    rebuildGrid();
}

void DeckView::rebuildGrid() {
    if (!m_grid || !lv_obj_is_valid(m_grid)) return;
    lv_obj_clean(m_grid);

    const DeckProfile& profile = kProfiles[m_activeProfile % kProfileCount];
    for (size_t i = 0; i < kGridSize; i++) {
        const DeckAction& act = profile.items[i];
        int32_t col = static_cast<int32_t>(i % kGridCols);
        int32_t row = static_cast<int32_t>(i / kGridCols);

        lv_obj_t* b = lv_button_create(m_grid);
        lv_obj_set_grid_cell(b, LV_GRID_ALIGN_STRETCH, col, 1, LV_GRID_ALIGN_STRETCH, row, 1);
        lv_obj_set_style_bg_color(b, lv_color_hex(act.color), 0);
        lv_obj_set_style_radius(b, 12, 0);
        lv_obj_set_style_pad_all(b, 4, 0);
        lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(b, 4, 0);
        lv_obj_set_user_data(b, (void*)(uintptr_t)i);
        lv_obj_add_event_cb(b, deckBtnCb, LV_EVENT_CLICKED, this);

        lv_obj_t* lbl = lv_label_create(b);
        lv_label_set_text(lbl, act.label);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lbl, lv_color_white(), 0);
        lv_obj_remove_flag(lbl, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* hint = lv_label_create(b);
        lv_label_set_text(hint, act.hint);
        lv_obj_set_style_text_font(hint, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(hint, lv_color_white(), 0);
        lv_obj_set_style_text_opa(hint, LV_OPA_80, 0);
        lv_obj_remove_flag(hint, LV_OBJ_FLAG_CLICKABLE);
    }
}

void DeckView::refreshStatus() {
    if (!m_statusLabel || !lv_obj_is_valid(m_statusLabel)) return;
    auto mode = cbdos::usb::UsbManager::getInstance().getBootMode();
    if (mode != cbdos::usb::UsbMode::Hid) {
        char modeBuf[48];
        snprintf(modeBuf, sizeof(modeBuf), "Modo %s", usbModeName(mode));
        lv_label_set_text(m_statusLabel, modeBuf);
        return;
    }
    bool en = cbdos::hid::isEnabled();
    bool conn = cbdos::hid::isConnected();
    bool ready = cbdos::hid::isReady();
    char buf[96];
    if (!en)
        snprintf(buf, sizeof(buf), "HID inactivo");
    else if (!conn)
        snprintf(buf, sizeof(buf), "Conecta USB-OTG al PC");
    else if (!ready)
        snprintf(buf, sizeof(buf), "PC enumerando...");
    else
        snprintf(buf, sizeof(buf), "PC conectado");
    lv_label_set_text(m_statusLabel, buf);
}

void DeckView::openUsbModalCb(lv_event_t* e) {
    (void)e;
    UsbModal::show();
}

void DeckView::profileBtnCb(lv_event_t* e) {
    auto* self = static_cast<DeckView*>(lv_event_get_user_data(e));
    lv_obj_t* btn = (lv_obj_t*)lv_event_get_target(e);
    if (!self || !btn) return;
    size_t idx = (size_t)(uintptr_t)lv_obj_get_user_data(btn);
    if (idx >= kProfileCount || idx == self->m_activeProfile) return;
    self->m_activeProfile = idx;
    self->updateProfileStyles();
    self->rebuildGrid();
}

void DeckView::deckBtnCb(lv_event_t* e) {
    auto* self = static_cast<DeckView*>(lv_event_get_user_data(e));
    lv_obj_t* b = (lv_obj_t*)lv_event_get_target(e);
    if (!self || !b) return;
    size_t idx = (size_t)(uintptr_t)lv_obj_get_user_data(b);
    if (idx >= kGridSize) return;

    auto mode = cbdos::usb::UsbManager::getInstance().getBootMode();
    if (mode != cbdos::usb::UsbMode::Hid) {
        char buf[64];
        snprintf(buf, sizeof(buf), "Modo %s activo: cambia a HID", usbModeName(mode));
        UIManager::showToast(buf);
        return;
    }
    if (!cbdos::hid::isEnabled()) {
        UIManager::showToast("HID no disponible");
        return;
    }
    if (!cbdos::hid::isConnected()) {
        UIManager::showToast("Sin PC: conecta USB-OTG");
        return;
    }

    const DeckAction& act = kProfiles[self->m_activeProfile % kProfileCount].items[idx];
    cbdos::hid::sendCombo({act.key}, act.mod);
    UIManager::showToast(act.label);
    self->refreshStatus();
}

void DeckView::statusTimerCb(lv_timer_t* t) {
    auto* self = static_cast<DeckView*>(lv_timer_get_user_data(t));
    if (self) self->refreshStatus();
}

}  // namespace ui
}  // namespace cbdos
