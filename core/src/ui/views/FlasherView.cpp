#include "cbdos_build_profile.h"
#if CBDOS_FEATURE_FLASHER

#include "FlasherView.hpp"
#include "../themes/DefaultTheme.h"
#include "../UIManager.hpp"
#include "../components/HeaderBar.hpp"
#include "cbdos/flasher.hpp"
#include "cbdos/display.hpp"
#include "cbdos/system.hpp"
#include "cbdos/storage.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>
#include <vector>

namespace cbdos {
namespace ui {

static FlasherView* s_activeFlasherView = nullptr;

static std::string buildPinDropdownString(const std::vector<cbdos::flasher::FlasherPinOption>& list) {
    std::string s;
    for (size_t i = 0; i < list.size(); ++i) {
        if (i > 0) s += "\n";
        s += list[i].label;
    }
    return s;
}

static int findPinIndex(const std::vector<cbdos::flasher::FlasherPinOption>& list, int gpio) {
    for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].gpio == gpio) return static_cast<int>(i);
    }
    return 0;
}

static int baudToIndex(uint32_t baud) {
    switch (baud) {
        case 230400: return 1;
        case 460800: return 2;
        case 921600: return 3;
        case 115200:
        default:     return 0;
    }
}

static std::string formatSocLabel(const std::string& rawSoc) {
    if (rawSoc.empty() || rawSoc == "unknown") return "";
    if (rawSoc == "esp32p4" || rawSoc == "esp32-p4") return "ESP32-P4";
    if (rawSoc == "esp32s3" || rawSoc == "esp32-s3") return "ESP32-S3";
    if (rawSoc == "esp32c6" || rawSoc == "esp32-c6") return "ESP32-C6";
    if (rawSoc == "esp32c3" || rawSoc == "esp32-c3") return "ESP32-C3";
    std::string out = rawSoc;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return out;
}

static lv_color_t signalBadgeColor(const std::string& sig) {
    if (sig == "TX") return lv_color_hex(0x00F5D4);    // Cyan
    if (sig == "RX") return lv_color_hex(0xA78BFA);    // Violeta
    if (sig == "BOOT") return lv_color_hex(0xF59E0B);  // Ambar
    if (sig == "RST") return lv_color_hex(0xF87171);   // Coral/Rojo
    if (sig == "GND") return lv_color_hex(0x94A3B8);   // Gris
    return DefaultTheme::getPrimaryAccent();           // Mint (USB-C / Chips / Boot auto)
}

static void styleDropdown(lv_obj_t* dd, const lv_font_t* font = &lv_font_montserrat_12) {
    if (!dd) return;
    lv_obj_set_style_bg_color(dd, lv_color_hex(0x11131A), 0);
    lv_obj_set_style_bg_opa(dd, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(dd, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_border_color(dd, lv_color_hex(0x2E3444), 0);
    lv_obj_set_style_border_width(dd, 1, 0);
    lv_obj_set_style_radius(dd, 8, 0);
    lv_obj_set_style_text_font(dd, font, 0);
}

static void makeTransparentRow(lv_obj_t* row) {
    if (!row) return;
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    DefaultTheme::disableScroll(row);
}

static lv_obj_t* createLabeledDropdown(lv_obj_t* parent, const char* labelText,
                                       const std::string& options, int widthPct) {
    lv_obj_t* col = lv_obj_create(parent);
    lv_obj_set_width(col, lv_pct(widthPct));
    lv_obj_set_height(col, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_bg_opa(col, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(col, 0, 0);
    lv_obj_set_style_pad_all(col, 0, 0);
    lv_obj_set_style_pad_row(col, 4, 0);
    DefaultTheme::disableScroll(col);

    lv_obj_t* lbl = lv_label_create(col);
    lv_label_set_text(lbl, labelText);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl, DefaultTheme::getMutedTextColor(), 0);

    lv_obj_t* dd = lv_dropdown_create(col);
    lv_dropdown_set_options(dd, options.c_str());
    lv_obj_set_width(dd, lv_pct(100));
    styleDropdown(dd, &lv_font_montserrat_12);
    return dd;
}

FlasherView::FlasherView()
    : BaseView("Flasheador Universal") {
}

void FlasherView::buildPinLists() {
    m_txRxPins = cbdos::flasher::getAvailablePins();
    m_bootRstPins.clear();
    m_bootRstPins.push_back({-1, "Manual (Sin pin)"});
    for (const auto& p : m_txRxPins) {
        m_bootRstPins.push_back(p);
    }
}

bool FlasherView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;
    s_activeFlasherView = this;

    m_hostInfo = cbdos::flasher::getHostInfo();
    m_presets = cbdos::flasher::getPresets();
    buildPinLists();

    m_selectedPresetIndex = 0;
    m_pinsExpanded = false;
    if (!m_presets.empty()) {
        m_currentConfig = m_presets[0].config;
        m_pinsExpanded = m_presets[0].isManual;
    } else {
        m_currentConfig = cbdos::flasher::getDefaultConfig();
    }

    // Contenedor principal scrollable
    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 12, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(m_container, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(m_container, 10, 0);
    lv_obj_set_scrollbar_mode(m_container, LV_SCROLLBAR_MODE_AUTO);

    // ─────────────────────────────────────────────────────────────
    // 1. Card: Modo de Flasheo & Conexion
    // ─────────────────────────────────────────────────────────────
    lv_obj_t* cardMode = lv_obj_create(m_container);
    lv_obj_set_width(cardMode, lv_pct(100));
    lv_obj_set_height(cardMode, LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(cardMode, 14);
    lv_obj_set_flex_flow(cardMode, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(cardMode, 12, 0);
    lv_obj_set_style_pad_row(cardMode, 8, 0);

    // Cabecera: Titulo + Badge de la placa actual (leida del CDT)
    lv_obj_t* modeHeader = lv_obj_create(cardMode);
    makeTransparentRow(modeHeader);

    m_lblModeTitle = lv_label_create(modeHeader);
    lv_label_set_text(m_lblModeTitle, LV_SYMBOL_USB " Modo de Flasheo");
    lv_obj_set_style_text_font(m_lblModeTitle, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(m_lblModeTitle, DefaultTheme::getPrimaryAccent(), 0);

    m_badgeBoard = lv_obj_create(modeHeader);
    lv_obj_set_size(m_badgeBoard, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(m_badgeBoard, lv_color_hex(0x11131A), 0);
    lv_obj_set_style_border_color(m_badgeBoard, lv_color_hex(0x2E3444), 0);
    lv_obj_set_style_border_width(m_badgeBoard, 1, 0);
    lv_obj_set_style_radius(m_badgeBoard, 10, 0);
    lv_obj_set_style_pad_ver(m_badgeBoard, 3, 0);
    lv_obj_set_style_pad_hor(m_badgeBoard, 8, 0);
    DefaultTheme::disableScroll(m_badgeBoard);

    std::string boardBadgeText = m_hostInfo.boardName.empty() ? "Board" : m_hostInfo.boardName;
    std::string socPretty = formatSocLabel(m_hostInfo.socName);
    if (!socPretty.empty()) {
        boardBadgeText += " · " + socPretty;
    }

    lv_obj_t* lblBoardBadge = lv_label_create(m_badgeBoard);
    lv_label_set_text(lblBoardBadge, boardBadgeText.c_str());
    lv_obj_set_style_text_font(lblBoardBadge, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblBoardBadge, DefaultTheme::getMutedTextColor(), 0);

    // Dropdown de modos / presets
    std::string dropdownOptions;
    for (size_t i = 0; i < m_presets.size(); ++i) {
        if (i > 0) dropdownOptions += "\n";
        dropdownOptions += m_presets[i].name;
    }

    m_ddPresets = lv_dropdown_create(cardMode);
    lv_dropdown_set_options(m_ddPresets, dropdownOptions.empty() ? "Manual (UART)" : dropdownOptions.c_str());
    lv_obj_set_width(m_ddPresets, lv_pct(100));
    styleDropdown(m_ddPresets, &lv_font_montserrat_14);
    lv_dropdown_set_selected(m_ddPresets, m_selectedPresetIndex);
    lv_obj_add_event_cb(m_ddPresets, presetChangedCb, LV_EVENT_VALUE_CHANGED, this);

    m_lblPresetDesc = lv_label_create(cardMode);
    lv_obj_set_width(m_lblPresetDesc, lv_pct(100));
    lv_obj_set_style_text_font(m_lblPresetDesc, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblPresetDesc, DefaultTheme::getMutedTextColor(), 0);

    // Contenedor estructurado de conexiones (sin ASCII)
    m_wiringCont = lv_obj_create(cardMode);
    lv_obj_set_width(m_wiringCont, lv_pct(100));
    lv_obj_set_height(m_wiringCont, LV_SIZE_CONTENT);
    DefaultTheme::applySunkenCard(m_wiringCont, 10);
    lv_obj_set_flex_flow(m_wiringCont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_wiringCont, 8, 0);
    lv_obj_set_style_pad_row(m_wiringCont, 6, 0);

    // Boton toggle opcional para ajustar pines / UART cuando hay preset
    m_btnTogglePins = lv_button_create(cardMode);
    lv_obj_set_width(m_btnTogglePins, lv_pct(100));
    lv_obj_set_height(m_btnTogglePins, 34);
    DefaultTheme::applyButton(m_btnTogglePins, 8);
    lv_obj_add_event_cb(m_btnTogglePins, togglePinsBtnCb, LV_EVENT_CLICKED, this);

    m_lblTogglePins = lv_label_create(m_btnTogglePins);
    lv_label_set_text(m_lblTogglePins, LV_SYMBOL_SETTINGS " Ajustar pines / UART");
    lv_obj_set_style_text_font(m_lblTogglePins, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblTogglePins, DefaultTheme::getTextColor(), 0);
    lv_obj_center(m_lblTogglePins);

    // ─────────────────────────────────────────────────────────────
    // 2. Card: Configuracion de Pines y UART (Contextual / Plegable)
    // ─────────────────────────────────────────────────────────────
    m_cardPinConfig = lv_obj_create(m_container);
    lv_obj_set_width(m_cardPinConfig, lv_pct(100));
    lv_obj_set_height(m_cardPinConfig, LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(m_cardPinConfig, 14);
    lv_obj_set_flex_flow(m_cardPinConfig, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_cardPinConfig, 12, 0);
    lv_obj_set_style_pad_row(m_cardPinConfig, 8, 0);

    m_lblPinTitle = lv_label_create(m_cardPinConfig);
    lv_label_set_text(m_lblPinTitle, LV_SYMBOL_EDIT " Configuracion de Pines y UART");
    lv_obj_set_style_text_font(m_lblPinTitle, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(m_lblPinTitle, DefaultTheme::getPrimaryAccent(), 0);

    if (m_txRxPins.empty()) {
        lv_obj_t* lblNoPins = lv_label_create(m_cardPinConfig);
        lv_label_set_text(lblNoPins, "Esta placa no tiene pines UART libres en el CDT.");
        lv_obj_set_width(lblNoPins, lv_pct(100));
        lv_obj_set_style_text_font(lblNoPins, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblNoPins, DefaultTheme::getMutedTextColor(), 0);
    } else {
        std::string txRxOpts = buildPinDropdownString(m_txRxPins);
        std::string bootRstOpts = buildPinDropdownString(m_bootRstPins);

        lv_obj_t* row1 = lv_obj_create(m_cardPinConfig);
        makeTransparentRow(row1);
        m_ddTxPin = createLabeledDropdown(row1, "TX (Host -> Target RX)", txRxOpts, 48);
        lv_obj_add_event_cb(m_ddTxPin, pinDropdownChangedCb, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void*>(1));
        m_ddRxPin = createLabeledDropdown(row1, "RX (Host <- Target TX)", txRxOpts, 48);
        lv_obj_add_event_cb(m_ddRxPin, pinDropdownChangedCb, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void*>(2));

        lv_obj_t* row2 = lv_obj_create(m_cardPinConfig);
        makeTransparentRow(row2);
        m_ddBootPin = createLabeledDropdown(row2, "BOOT (IO0 / IO9)", bootRstOpts, 48);
        lv_obj_add_event_cb(m_ddBootPin, pinDropdownChangedCb, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void*>(3));
        m_ddRstPin = createLabeledDropdown(row2, "RST / EN", bootRstOpts, 48);
        lv_obj_add_event_cb(m_ddRstPin, pinDropdownChangedCb, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void*>(4));

        lv_obj_t* row3 = lv_obj_create(m_cardPinConfig);
        makeTransparentRow(row3);
        lv_obj_t* lblBaud = lv_label_create(row3);
        lv_label_set_text(lblBaud, "Velocidad UART:");
        lv_obj_set_style_text_font(lblBaud, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblBaud, DefaultTheme::getTextColor(), 0);

        m_ddBaud = lv_dropdown_create(row3);
        lv_dropdown_set_options(m_ddBaud, "115200\n230400\n460800\n921600");
        lv_obj_set_width(m_ddBaud, lv_pct(52));
        styleDropdown(m_ddBaud, &lv_font_montserrat_12);
        lv_obj_add_event_cb(m_ddBaud, baudChangedCb, LV_EVENT_VALUE_CHANGED, this);
    }

    // ─────────────────────────────────────────────────────────────
    // 3. Card: Firmware (.bin)
    // ─────────────────────────────────────────────────────────────
    lv_obj_t* cardFirmware = lv_obj_create(m_container);
    lv_obj_set_width(cardFirmware, lv_pct(100));
    lv_obj_set_height(cardFirmware, LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(cardFirmware, 14);
    lv_obj_set_flex_flow(cardFirmware, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(cardFirmware, 12, 0);
    lv_obj_set_style_pad_row(cardFirmware, 8, 0);

    lv_obj_t* rowFwHeader = lv_obj_create(cardFirmware);
    makeTransparentRow(rowFwHeader);

    m_lblFwTitle = lv_label_create(rowFwHeader);
    lv_label_set_text(m_lblFwTitle, LV_SYMBOL_FILE " Firmware (.bin)");
    lv_obj_set_style_text_font(m_lblFwTitle, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(m_lblFwTitle, DefaultTheme::getPrimaryAccent(), 0);

    m_btnPickFile = lv_button_create(rowFwHeader);
    lv_obj_set_width(m_btnPickFile, lv_pct(44));
    lv_obj_set_height(m_btnPickFile, 34);
    DefaultTheme::applyButton(m_btnPickFile, 8);
    lv_obj_add_event_cb(m_btnPickFile, pickFileBtnCb, LV_EVENT_CLICKED, this);

    lv_obj_t* lblPick = lv_label_create(m_btnPickFile);
    lv_label_set_text(lblPick, LV_SYMBOL_DIRECTORY " Explorar SD");
    lv_obj_set_style_text_font(lblPick, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblPick, DefaultTheme::getTextColor(), 0);
    lv_obj_center(lblPick);

    lv_obj_t* fwPathBox = lv_obj_create(cardFirmware);
    lv_obj_set_width(fwPathBox, lv_pct(100));
    lv_obj_set_height(fwPathBox, LV_SIZE_CONTENT);
    DefaultTheme::applySunkenCard(fwPathBox, 8);
    lv_obj_set_style_pad_all(fwPathBox, 8, 0);

    m_lblFirmwareSource = lv_label_create(fwPathBox);
    lv_obj_set_width(m_lblFirmwareSource, lv_pct(100));
    lv_label_set_long_mode(m_lblFirmwareSource, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_font(m_lblFirmwareSource, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblFirmwareSource, DefaultTheme::getMutedTextColor(), 0);

    lv_obj_t* rowOffset = lv_obj_create(cardFirmware);
    makeTransparentRow(rowOffset);

    lv_obj_t* lblOffset = lv_label_create(rowOffset);
    lv_label_set_text(lblOffset, "Offset Flash:");
    lv_obj_set_style_text_font(lblOffset, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblOffset, DefaultTheme::getTextColor(), 0);

    m_ddOffset = lv_dropdown_create(rowOffset);
    lv_dropdown_set_options(m_ddOffset, "0x0 (Completo)\n0x10000 (App)\nPersonalizado (Hex)");
    lv_obj_set_width(m_ddOffset, lv_pct(58));
    styleDropdown(m_ddOffset, &lv_font_montserrat_12);
    lv_obj_add_event_cb(m_ddOffset, offsetChangedCb, LV_EVENT_VALUE_CHANGED, this);

    m_rowCustomOffset = lv_obj_create(cardFirmware);
    makeTransparentRow(m_rowCustomOffset);

    lv_obj_t* lblCustomOffset = lv_label_create(m_rowCustomOffset);
    lv_label_set_text(lblCustomOffset, "Direccion (Hex):");
    lv_obj_set_style_text_font(lblCustomOffset, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblCustomOffset, DefaultTheme::getMutedTextColor(), 0);

    m_taCustomOffset = lv_textarea_create(m_rowCustomOffset);
    lv_obj_set_width(m_taCustomOffset, lv_pct(55));
    lv_textarea_set_one_line(m_taCustomOffset, true);
    lv_textarea_set_max_length(m_taCustomOffset, 10);
    lv_textarea_set_accepted_chars(m_taCustomOffset, "0123456789abcdefABCDEFxX");
    lv_textarea_set_placeholder_text(m_taCustomOffset, "ej. 0x8000");
    lv_textarea_set_text(m_taCustomOffset, "0x0");
    DefaultTheme::applyTextArea(m_taCustomOffset, 8);
    lv_obj_set_style_text_font(m_taCustomOffset, &lv_font_montserrat_12, 0);
    lv_obj_add_event_cb(m_taCustomOffset, customOffsetFocusCb, LV_EVENT_FOCUSED, this);
    lv_obj_add_event_cb(m_taCustomOffset, customOffsetFocusCb, LV_EVENT_DEFOCUSED, this);
    lv_obj_add_event_cb(m_taCustomOffset, customOffsetChangedCb, LV_EVENT_VALUE_CHANGED, this);
    lv_obj_add_flag(m_rowCustomOffset, LV_OBJ_FLAG_HIDDEN);

    // ─────────────────────────────────────────────────────────────
    // 4. Card: Ejecucion y Progreso
    // ─────────────────────────────────────────────────────────────
    lv_obj_t* cardControl = lv_obj_create(m_container);
    lv_obj_set_width(cardControl, lv_pct(100));
    lv_obj_set_height(cardControl, LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(cardControl, 14);
    lv_obj_set_flex_flow(cardControl, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(cardControl, 12, 0);
    lv_obj_set_style_pad_row(cardControl, 8, 0);

    lv_obj_t* rowStatus = lv_obj_create(cardControl);
    makeTransparentRow(rowStatus);

    m_lblStatus = lv_label_create(rowStatus);
    lv_label_set_text(m_lblStatus, "Listo para flashear");
    lv_obj_set_flex_grow(m_lblStatus, 1);
    lv_label_set_long_mode(m_lblStatus, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(m_lblStatus, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(m_lblStatus, DefaultTheme::getTextColor(), 0);

    m_lblPercent = lv_label_create(rowStatus);
    lv_label_set_text(m_lblPercent, "0%");
    lv_obj_set_style_text_font(m_lblPercent, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(m_lblPercent, DefaultTheme::getPrimaryAccent(), 0);

    m_barProgress = lv_bar_create(cardControl);
    lv_obj_set_width(m_barProgress, lv_pct(100));
    lv_obj_set_height(m_barProgress, 12);
    lv_bar_set_range(m_barProgress, 0, 100);
    lv_bar_set_value(m_barProgress, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(m_barProgress, lv_color_hex(0x11131A), LV_PART_MAIN);
    lv_obj_set_style_bg_color(m_barProgress, DefaultTheme::getPrimaryAccent(), LV_PART_INDICATOR);
    lv_obj_set_style_radius(m_barProgress, 6, LV_PART_MAIN);
    lv_obj_set_style_radius(m_barProgress, 6, LV_PART_INDICATOR);

    m_lblLog = lv_label_create(cardControl);
    lv_label_set_text(m_lblLog, "Selecciona un archivo .bin y presiona Iniciar.");
    lv_obj_set_width(m_lblLog, lv_pct(100));
    lv_label_set_long_mode(m_lblLog, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(m_lblLog, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblLog, DefaultTheme::getMutedTextColor(), 0);

    m_btnStart = lv_button_create(cardControl);
    lv_obj_set_width(m_btnStart, lv_pct(100));
    lv_obj_set_height(m_btnStart, 46);
    DefaultTheme::applyButton(m_btnStart, 12);
    lv_obj_set_style_bg_color(m_btnStart, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_set_style_bg_opa(m_btnStart, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m_btnStart, 0, 0);
    lv_obj_add_event_cb(m_btnStart, startFlashCb, LV_EVENT_CLICKED, this);

    m_lblBtn = lv_label_create(m_btnStart);
    lv_label_set_text(m_lblBtn, LV_SYMBOL_DOWNLOAD " Iniciar Flasheo");
    lv_obj_set_style_text_font(m_lblBtn, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(m_lblBtn, lv_color_hex(0x0F172A), 0);
    lv_obj_center(m_lblBtn);

    updateUIFromConfig();
    return true;
}

void FlasherView::onDestroy() {
    hideKeyboard();
    closeFilePickerModal();
    s_activeFlasherView = nullptr;
    BaseView::onDestroy();
}

void FlasherView::hideKeyboard() {
    if (m_keyboard && lv_obj_is_valid(m_keyboard)) {
        lv_obj_delete(m_keyboard);
    }
    m_keyboard = nullptr;
}

bool FlasherView::parseCustomOffset(uint32_t& outOffset) const {
    if (!m_taCustomOffset || !lv_obj_is_valid(m_taCustomOffset)) return false;
    const char* txt = lv_textarea_get_text(m_taCustomOffset);
    if (!txt || txt[0] == '\0') return false;

    const char* p = txt;
    while (*p == ' ' || *p == '\t') ++p;
    if (*p == '\0') return false;

    char* endPtr = nullptr;
    unsigned long val = strtoul(p, &endPtr, 16);
    if (endPtr == p) return false;
    while (*endPtr == ' ' || *endPtr == '\t') ++endPtr;
    if (*endPtr != '\0') return false;

    outOffset = static_cast<uint32_t>(val);
    return true;
}

void FlasherView::onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) {
    (void)theme;
    if (!m_container || !lv_obj_is_valid(m_container)) return;
    lv_color_t accent = lv_color_hex(palette.accent);
    if (m_lblModeTitle && lv_obj_is_valid(m_lblModeTitle)) {
        lv_obj_set_style_text_color(m_lblModeTitle, accent, 0);
    }
    if (m_lblPinTitle && lv_obj_is_valid(m_lblPinTitle)) {
        lv_obj_set_style_text_color(m_lblPinTitle, accent, 0);
    }
    if (m_lblFwTitle && lv_obj_is_valid(m_lblFwTitle)) {
        lv_obj_set_style_text_color(m_lblFwTitle, accent, 0);
    }
    if (m_lblPercent && lv_obj_is_valid(m_lblPercent)) {
        lv_obj_set_style_text_color(m_lblPercent, accent, 0);
    }
    if (m_barProgress && lv_obj_is_valid(m_barProgress)) {
        lv_obj_set_style_bg_color(m_barProgress, accent, LV_PART_INDICATOR);
    }
    if (m_btnStart && lv_obj_is_valid(m_btnStart)) {
        lv_obj_set_style_bg_color(m_btnStart, accent, 0);
    }
}

void FlasherView::renderWiringRows(const std::vector<cbdos::flasher::WiringItem>& items) {
    if (!m_wiringCont || !lv_obj_is_valid(m_wiringCont)) return;
    lv_obj_clean(m_wiringCont);

    if (items.empty()) {
        lv_obj_add_flag(m_wiringCont, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    lv_obj_remove_flag(m_wiringCont, LV_OBJ_FLAG_HIDDEN);

    for (const auto& item : items) {
        lv_obj_t* row = lv_obj_create(m_wiringCont);
        lv_obj_set_width(row, lv_pct(100));
        lv_obj_set_height(row, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_set_style_pad_column(row, 8, 0);
        DefaultTheme::disableScroll(row);

        // Badge de senal
        lv_obj_t* badge = lv_obj_create(row);
        lv_obj_set_width(badge, 56);
        lv_obj_set_height(badge, LV_SIZE_CONTENT);
        lv_color_t badgeClr = signalBadgeColor(item.signal);
        lv_obj_set_style_bg_color(badge, badgeClr, 0);
        lv_obj_set_style_bg_opa(badge, LV_OPA_20, 0);
        lv_obj_set_style_border_color(badge, badgeClr, 0);
        lv_obj_set_style_border_width(badge, 1, 0);
        lv_obj_set_style_radius(badge, 6, 0);
        lv_obj_set_style_pad_ver(badge, 2, 0);
        lv_obj_set_style_pad_hor(badge, 4, 0);
        DefaultTheme::disableScroll(badge);

        lv_obj_t* lblSig = lv_label_create(badge);
        lv_label_set_text(lblSig, item.signal.c_str());
        lv_obj_set_style_text_font(lblSig, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblSig, badgeClr, 0);
        lv_obj_center(lblSig);

        // Host
        lv_obj_t* lblHost = lv_label_create(row);
        lv_label_set_text(lblHost, item.host.c_str());
        lv_obj_set_style_text_font(lblHost, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblHost, DefaultTheme::getTextColor(), 0);

        // Flecha
        lv_obj_t* lblArrow = lv_label_create(row);
        lv_label_set_text(lblArrow, LV_SYMBOL_RIGHT);
        lv_obj_set_style_text_font(lblArrow, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblArrow, DefaultTheme::getMutedTextColor(), 0);

        // Target
        lv_obj_t* lblTarget = lv_label_create(row);
        lv_label_set_text(lblTarget, item.target.c_str());
        lv_obj_set_flex_grow(lblTarget, 1);
        lv_label_set_long_mode(lblTarget, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(lblTarget, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lblTarget, DefaultTheme::getMutedTextColor(), 0);
    }
}

void FlasherView::updateUIFromConfig() {
    bool isUsb = (m_currentConfig.transport == cbdos::flasher::FlasherTransport::USB_CDC_NATIVE);
    bool isManual = false;

    if (m_selectedPresetIndex >= 0 && m_selectedPresetIndex < static_cast<int>(m_presets.size())) {
        const auto& preset = m_presets[m_selectedPresetIndex];
        isManual = preset.isManual;
        if (m_lblPresetDesc) {
            if (preset.description.empty()) {
                lv_obj_add_flag(m_lblPresetDesc, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_label_set_text(m_lblPresetDesc, preset.description.c_str());
                lv_obj_remove_flag(m_lblPresetDesc, LV_OBJ_FLAG_HIDDEN);
            }
        }
        renderWiringRows(preset.wiring);
    } else {
        if (m_lblPresetDesc) {
            lv_label_set_text(m_lblPresetDesc, "");
            lv_obj_add_flag(m_lblPresetDesc, LV_OBJ_FLAG_HIDDEN);
        }
        if (m_wiringCont) lv_obj_add_flag(m_wiringCont, LV_OBJ_FLAG_HIDDEN);
    }

    // Boton toggle: oculto en USB Host y oculto en Manual (donde ya esta abierto)
    if (m_btnTogglePins) {
        if (isUsb || isManual) {
            lv_obj_add_flag(m_btnTogglePins, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_remove_flag(m_btnTogglePins, LV_OBJ_FLAG_HIDDEN);
            if (m_lblTogglePins) {
                lv_label_set_text(m_lblTogglePins, m_pinsExpanded
                    ? LV_SYMBOL_UP " Ocultar pines / UART"
                    : LV_SYMBOL_SETTINGS " Ajustar pines / UART");
            }
        }
    }

    // Tarjeta de configuracion de pines: oculta por defecto en presets, visible en Manual o si se expande
    if (m_cardPinConfig) {
        bool showPins = !isUsb && (isManual || m_pinsExpanded);
        if (showPins) {
            lv_obj_remove_flag(m_cardPinConfig, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_cardPinConfig, LV_OBJ_FLAG_HIDDEN);
        }
    }

    if (m_ddTxPin && !m_txRxPins.empty()) {
        lv_dropdown_set_selected(m_ddTxPin, findPinIndex(m_txRxPins, m_currentConfig.txPin));
    }
    if (m_ddRxPin && !m_txRxPins.empty()) {
        lv_dropdown_set_selected(m_ddRxPin, findPinIndex(m_txRxPins, m_currentConfig.rxPin));
    }
    if (m_ddBootPin && !m_bootRstPins.empty()) {
        lv_dropdown_set_selected(m_ddBootPin, findPinIndex(m_bootRstPins, m_currentConfig.bootPin));
    }
    if (m_ddRstPin && !m_bootRstPins.empty()) {
        lv_dropdown_set_selected(m_ddRstPin, findPinIndex(m_bootRstPins, m_currentConfig.rstPin));
    }
    if (m_ddBaud) {
        lv_dropdown_set_selected(m_ddBaud, baudToIndex(m_currentConfig.baudRate));
    }
    if (m_ddOffset) {
        int offsetIdx = m_customOffsetMode ? 2 : ((m_currentConfig.flashOffset == 0x10000) ? 1 : 0);
        lv_dropdown_set_selected(m_ddOffset, offsetIdx);
    }
    if (m_rowCustomOffset) {
        if (m_customOffsetMode) {
            lv_obj_remove_flag(m_rowCustomOffset, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_rowCustomOffset, LV_OBJ_FLAG_HIDDEN);
        }
    }

    if (m_lblFirmwareSource) {
        if (m_currentConfig.binPath.empty()) {
            lv_label_set_text(m_lblFirmwareSource, "Ningun archivo seleccionado");
            lv_obj_set_style_text_color(m_lblFirmwareSource, DefaultTheme::getMutedTextColor(), 0);
        } else {
            std::string displayPath = m_currentConfig.binPath;
            lv_label_set_text(m_lblFirmwareSource, displayPath.c_str());
            lv_obj_set_style_text_color(m_lblFirmwareSource, DefaultTheme::getPrimaryAccent(), 0);
        }
    }
}

void FlasherView::presetChangedCb(lv_event_t* e) {
    (void)e;
    auto* view = s_activeFlasherView;
    if (!view || !view->m_ddPresets) return;

    view->m_selectedPresetIndex = static_cast<int>(lv_dropdown_get_selected(view->m_ddPresets));
    if (view->m_selectedPresetIndex >= 0 && view->m_selectedPresetIndex < static_cast<int>(view->m_presets.size())) {
        // Preservar firmware y offset seleccionados al cambiar de preset
        std::string savedBinPath = view->m_currentConfig.binPath;
        uint32_t savedOffset = view->m_currentConfig.flashOffset;

        const auto& preset = view->m_presets[view->m_selectedPresetIndex];
        view->m_currentConfig = preset.config;
        view->m_currentConfig.binPath = savedBinPath;
        view->m_currentConfig.flashOffset = savedOffset;
        view->m_pinsExpanded = preset.isManual;
        view->updateUIFromConfig();
    }
}

void FlasherView::togglePinsBtnCb(lv_event_t* e) {
    (void)e;
    auto* view = s_activeFlasherView;
    if (!view) return;
    view->m_pinsExpanded = !view->m_pinsExpanded;
    view->updateUIFromConfig();
}

void FlasherView::baudChangedCb(lv_event_t* e) {
    (void)e;
    auto* view = s_activeFlasherView;
    if (!view || !view->m_ddBaud) return;

    uint32_t sel = lv_dropdown_get_selected(view->m_ddBaud);
    switch (sel) {
        case 1: view->m_currentConfig.baudRate = 230400; break;
        case 2: view->m_currentConfig.baudRate = 460800; break;
        case 3: view->m_currentConfig.baudRate = 921600; break;
        case 0:
        default: view->m_currentConfig.baudRate = 115200; break;
    }
}

void FlasherView::offsetChangedCb(lv_event_t* e) {
    (void)e;
    auto* view = s_activeFlasherView;
    if (!view || !view->m_ddOffset) return;

    uint32_t sel = lv_dropdown_get_selected(view->m_ddOffset);
    if (sel == 0) {
        view->m_customOffsetMode = false;
        view->m_currentConfig.flashOffset = 0x0;
        view->hideKeyboard();
    } else if (sel == 1) {
        view->m_customOffsetMode = false;
        view->m_currentConfig.flashOffset = 0x10000;
        view->hideKeyboard();
    } else {
        view->m_customOffsetMode = true;
        if (view->m_taCustomOffset && lv_obj_is_valid(view->m_taCustomOffset)) {
            const char* cur = lv_textarea_get_text(view->m_taCustomOffset);
            if (!cur || cur[0] == '\0') {
                char buf[16];
                snprintf(buf, sizeof(buf), "0x%lx", static_cast<unsigned long>(view->m_currentConfig.flashOffset));
                lv_textarea_set_text(view->m_taCustomOffset, buf);
            }
        }
    }
    view->updateUIFromConfig();
}

void FlasherView::customOffsetFocusCb(lv_event_t* e) {
    auto* view = s_activeFlasherView;
    if (!view || !view->m_taCustomOffset) return;

    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_FOCUSED) {
        if (!view->m_keyboard || !lv_obj_is_valid(view->m_keyboard)) {
            view->m_keyboard = lv_keyboard_create(lv_layer_top());
            lv_obj_set_size(view->m_keyboard, lv_pct(100), lv_pct(42));
            lv_obj_align(view->m_keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
            lv_keyboard_set_textarea(view->m_keyboard, view->m_taCustomOffset);
            lv_obj_add_event_cb(view->m_keyboard, [](lv_event_t* ev) {
                (void)ev;
                auto* v = s_activeFlasherView;
                if (!v) return;
                uint32_t parsed = 0;
                if (v->parseCustomOffset(parsed)) {
                    v->m_currentConfig.flashOffset = parsed;
                }
                v->hideKeyboard();
            }, LV_EVENT_READY, nullptr);
            lv_obj_add_event_cb(view->m_keyboard, [](lv_event_t* ev) {
                (void)ev;
                auto* v = s_activeFlasherView;
                if (v) v->hideKeyboard();
            }, LV_EVENT_CANCEL, nullptr);
        }
    } else if (code == LV_EVENT_DEFOCUSED) {
        uint32_t parsed = 0;
        if (view->parseCustomOffset(parsed)) {
            view->m_currentConfig.flashOffset = parsed;
        }
        view->hideKeyboard();
    }
}

void FlasherView::customOffsetChangedCb(lv_event_t* e) {
    (void)e;
    auto* view = s_activeFlasherView;
    if (!view) return;
    uint32_t parsed = 0;
    if (view->parseCustomOffset(parsed)) {
        view->m_currentConfig.flashOffset = parsed;
    }
}

void FlasherView::pinDropdownChangedCb(lv_event_t* e) {
    auto* view = s_activeFlasherView;
    if (!view) return;

    int whichPin = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    lv_obj_t* dd = static_cast<lv_obj_t*>(lv_event_get_target(e));
    uint32_t sel = lv_dropdown_get_selected(dd);

    switch (whichPin) {
        case 1:
            if (sel < view->m_txRxPins.size()) view->m_currentConfig.txPin = view->m_txRxPins[sel].gpio;
            break;
        case 2:
            if (sel < view->m_txRxPins.size()) view->m_currentConfig.rxPin = view->m_txRxPins[sel].gpio;
            break;
        case 3:
            if (sel < view->m_bootRstPins.size()) view->m_currentConfig.bootPin = view->m_bootRstPins[sel].gpio;
            break;
        case 4:
            if (sel < view->m_bootRstPins.size()) view->m_currentConfig.rstPin = view->m_bootRstPins[sel].gpio;
            break;
    }
}

void FlasherView::startFlashCb(lv_event_t* e) {
    (void)e;
    auto* view = s_activeFlasherView;
    if (!view || cbdos::flasher::isBusy()) return;

    if (view->m_currentConfig.binPath.empty()) {
        if (view->m_lblStatus) {
            lv_label_set_text(view->m_lblStatus, "Falta archivo .bin");
            lv_obj_set_style_text_color(view->m_lblStatus, lv_color_hex(0xF59E0B), 0);
        }
        if (view->m_lblLog) {
            lv_label_set_text(view->m_lblLog, "Selecciona primero un archivo .bin");
        }
        return;
    }

    if (view->m_customOffsetMode) {
        uint32_t parsed = 0;
        if (!view->parseCustomOffset(parsed)) {
            if (view->m_lblStatus) {
                lv_label_set_text(view->m_lblStatus, "Offset invalido");
                lv_obj_set_style_text_color(view->m_lblStatus, lv_color_hex(0xF59E0B), 0);
            }
            if (view->m_lblLog) {
                lv_label_set_text(view->m_lblLog, "Offset hex invalido (ej. 0x8000)");
            }
            return;
        }
        view->m_currentConfig.flashOffset = parsed;
    }

    if (view->m_btnStart) {
        lv_obj_add_state(view->m_btnStart, LV_STATE_DISABLED);
    }
    if (view->m_lblBtn) {
        lv_label_set_text(view->m_lblBtn, "Flasheando...");
    }
    if (view->m_barProgress) {
        lv_bar_set_value(view->m_barProgress, 0, LV_ANIM_OFF);
    }
    if (view->m_lblPercent) {
        lv_label_set_text(view->m_lblPercent, "0%");
    }
    if (view->m_lblStatus) {
        lv_label_set_text(view->m_lblStatus, "Iniciando proceso...");
        lv_obj_set_style_text_color(view->m_lblStatus, lv_color_hex(0x60A5FA), 0);
    }

    cbdos::flasher::startFlash(view->m_currentConfig, [view](cbdos::flasher::FlasherStatus status, int percent, const char* message) {
        if (!s_activeFlasherView || s_activeFlasherView != view) return;

        if (cbdos::display::lock(200)) {
            if (view->m_barProgress && lv_obj_is_valid(view->m_barProgress)) {
                lv_bar_set_value(view->m_barProgress, percent, LV_ANIM_OFF);
            }
            if (view->m_lblPercent && lv_obj_is_valid(view->m_lblPercent)) {
                char pctBuf[16];
                snprintf(pctBuf, sizeof(pctBuf), "%d%%", percent);
                lv_label_set_text(view->m_lblPercent, pctBuf);
            }
            if (view->m_lblLog && lv_obj_is_valid(view->m_lblLog) && message) {
                lv_label_set_text(view->m_lblLog, message);
            }
            if (view->m_lblStatus && lv_obj_is_valid(view->m_lblStatus)) {
                if (status == cbdos::flasher::FlasherStatus::Failed) {
                    lv_label_set_text(view->m_lblStatus, "Error en flasheo");
                    lv_obj_set_style_text_color(view->m_lblStatus, lv_color_hex(0xEF4444), 0);
                } else if (status == cbdos::flasher::FlasherStatus::Success) {
                    lv_label_set_text(view->m_lblStatus, "Flasheo completado");
                    lv_obj_set_style_text_color(view->m_lblStatus, lv_color_hex(0x10B981), 0);
                } else {
                    lv_label_set_text(view->m_lblStatus, "Programando Flash...");
                    lv_obj_set_style_text_color(view->m_lblStatus, lv_color_hex(0x60A5FA), 0);
                }
            }

            if (status == cbdos::flasher::FlasherStatus::Success || status == cbdos::flasher::FlasherStatus::Failed) {
                if (view->m_btnStart && lv_obj_is_valid(view->m_btnStart)) {
                    lv_obj_remove_state(view->m_btnStart, LV_STATE_DISABLED);
                }
                if (view->m_lblBtn && lv_obj_is_valid(view->m_lblBtn)) {
                    lv_label_set_text(view->m_lblBtn, (status == cbdos::flasher::FlasherStatus::Success)
                        ? LV_SYMBOL_REFRESH " Flashear de nuevo"
                        : LV_SYMBOL_REFRESH " Reintentar");
                }
            }
            cbdos::display::unlock();
        }
    });
}

void FlasherView::openFilePickerModal(const std::string& startPath) {
    if (m_filePickerMask) closeFilePickerModal();

    m_pickerPath = startPath.empty() ? "/sdcard" : startPath;

    m_filePickerMask = lv_obj_create(lv_layer_top());
    lv_obj_set_size(m_filePickerMask, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(m_filePickerMask, 0, 0);
    lv_obj_set_style_bg_color(m_filePickerMask, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(m_filePickerMask, LV_OPA_80, 0);
    lv_obj_set_style_border_width(m_filePickerMask, 0, 0);
    lv_obj_set_style_pad_all(m_filePickerMask, 12, 0);
    lv_obj_set_flex_flow(m_filePickerMask, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(m_filePickerMask, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* card = lv_obj_create(m_filePickerMask);
    lv_obj_set_width(card, lv_pct(95));
    lv_obj_set_height(card, lv_pct(85));
    DefaultTheme::applyRaisedCard(card, 14);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(card, 12, 0);
    lv_obj_set_style_pad_row(card, 8, 0);

    lv_obj_t* header = lv_obj_create(card);
    makeTransparentRow(header);

    lv_obj_t* lblTitle = lv_label_create(header);
    lv_label_set_text(lblTitle, LV_SYMBOL_FILE " Seleccionar Firmware");
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblTitle, DefaultTheme::getPrimaryAccent(), 0);

    lv_obj_t* btnClose = lv_button_create(header);
    lv_obj_set_size(btnClose, 30, 30);
    DefaultTheme::applyButton(btnClose, 6);
    lv_obj_add_event_cb(btnClose, pickerCloseBtnCb, LV_EVENT_CLICKED, this);

    lv_obj_t* lblClose = lv_label_create(btnClose);
    lv_label_set_text(lblClose, LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_color(lblClose, DefaultTheme::getTextColor(), 0);
    lv_obj_center(lblClose);

    lv_obj_t* pathBar = lv_obj_create(card);
    lv_obj_set_width(pathBar, lv_pct(100));
    lv_obj_set_height(pathBar, 34);
    DefaultTheme::applySunkenCard(pathBar, 6);
    DefaultTheme::disableScroll(pathBar);
    lv_obj_set_flex_flow(pathBar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(pathBar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(pathBar, 2, 0);
    lv_obj_set_style_pad_column(pathBar, 6, 0);

    lv_obj_t* btnUp = lv_button_create(pathBar);
    lv_obj_set_size(btnUp, 28, 28);
    DefaultTheme::applyButton(btnUp, 4);
    lv_obj_add_event_cb(btnUp, pickerUpBtnCb, LV_EVENT_CLICKED, this);

    lv_obj_t* lblUp = lv_label_create(btnUp);
    lv_label_set_text(lblUp, LV_SYMBOL_UP);
    lv_obj_set_style_text_font(lblUp, &lv_font_montserrat_12, 0);
    lv_obj_center(lblUp);

    m_pickerPathLabel = lv_label_create(pathBar);
    lv_obj_set_flex_grow(m_pickerPathLabel, 1);
    lv_label_set_long_mode(m_pickerPathLabel, LV_LABEL_LONG_DOT);
    lv_label_set_text(m_pickerPathLabel, m_pickerPath.c_str());
    lv_obj_set_style_text_color(m_pickerPathLabel, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(m_pickerPathLabel, &lv_font_montserrat_12, 0);

    m_pickerListCont = lv_obj_create(card);
    lv_obj_set_width(m_pickerListCont, lv_pct(100));
    lv_obj_set_flex_grow(m_pickerListCont, 1);
    DefaultTheme::applySunkenCard(m_pickerListCont, 8);
    lv_obj_set_flex_flow(m_pickerListCont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_pickerListCont, 6, 0);
    lv_obj_set_style_pad_row(m_pickerListCont, 6, 0);
    lv_obj_set_scrollbar_mode(m_pickerListCont, LV_SCROLLBAR_MODE_AUTO);

    renderPickerFileList();
}

void FlasherView::closeFilePickerModal() {
    if (m_filePickerMask && lv_obj_is_valid(m_filePickerMask)) {
        lv_obj_delete_async(m_filePickerMask);
        m_filePickerMask = nullptr;
        m_pickerListCont = nullptr;
        m_pickerPathLabel = nullptr;
    }
}

void FlasherView::renderPickerFileList() {
    if (!m_pickerListCont || !lv_obj_is_valid(m_pickerListCont)) return;

    lv_obj_clean(m_pickerListCont);

    if (m_pickerPathLabel && lv_obj_is_valid(m_pickerPathLabel)) {
        lv_label_set_text(m_pickerPathLabel, m_pickerPath.c_str());
    }

    std::vector<cbdos::storage::FileEntry> files = cbdos::storage::listDir(m_pickerPath.c_str());

    std::sort(files.begin(), files.end(), [](const cbdos::storage::FileEntry& a, const cbdos::storage::FileEntry& b) {
        if (a.isDirectory != b.isDirectory) {
            return a.isDirectory > b.isDirectory;
        }
        return a.name < b.name;
    });

    if (files.empty()) {
        lv_obj_t* lblEmpty = lv_label_create(m_pickerListCont);
        lv_label_set_text(lblEmpty, "(No hay archivos o tarjeta inaccesible)");
        lv_obj_set_style_text_color(lblEmpty, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_font(lblEmpty, &lv_font_montserrat_12, 0);
        lv_obj_center(lblEmpty);
        return;
    }

    for (const auto& item : files) {
        bool isBin = false;
        if (!item.isDirectory) {
            std::string n = item.name;
            std::transform(n.begin(), n.end(), n.begin(), ::tolower);
            if (n.size() >= 4 && (n.rfind(".bin") == n.size() - 4 || n.rfind(".hex") == n.size() - 4)) {
                isBin = true;
            }
        }

        lv_obj_t* btnItem = lv_button_create(m_pickerListCont);
        lv_obj_set_width(btnItem, lv_pct(100));
        lv_obj_set_height(btnItem, 40);
        DefaultTheme::applyButton(btnItem, 6);

        if (item.isDirectory) {
            lv_obj_set_style_bg_color(btnItem, lv_color_hex(0x1B1E29), 0);
        } else if (isBin) {
            lv_obj_set_style_bg_color(btnItem, lv_color_hex(0x064E3B), 0);
        } else {
            lv_obj_set_style_bg_color(btnItem, lv_color_hex(0x11131A), 0);
        }

        lv_obj_set_flex_flow(btnItem, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(btnItem, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_all(btnItem, 6, 0);
        lv_obj_set_style_pad_column(btnItem, 8, 0);

        lv_obj_t* lblIcon = lv_label_create(btnItem);
        if (item.isDirectory) {
            lv_label_set_text(lblIcon, LV_SYMBOL_DIRECTORY);
            lv_obj_set_style_text_color(lblIcon, lv_color_hex(0xF59E0B), 0);
        } else if (isBin) {
            lv_label_set_text(lblIcon, LV_SYMBOL_FILE);
            lv_obj_set_style_text_color(lblIcon, lv_color_hex(0x10B981), 0);
        } else {
            lv_label_set_text(lblIcon, LV_SYMBOL_FILE);
            lv_obj_set_style_text_color(lblIcon, DefaultTheme::getMutedTextColor(), 0);
        }
        lv_obj_set_style_text_font(lblIcon, &lv_font_montserrat_14, 0);

        lv_obj_t* lblName = lv_label_create(btnItem);
        lv_obj_set_flex_grow(lblName, 1);
        lv_label_set_long_mode(lblName, LV_LABEL_LONG_DOT);
        lv_label_set_text(lblName, item.name.c_str());
        lv_obj_set_style_text_color(lblName, DefaultTheme::getTextColor(), 0);
        lv_obj_set_style_text_font(lblName, &lv_font_montserrat_12, 0);

        if (!item.isDirectory) {
            lv_obj_t* lblSize = lv_label_create(btnItem);
            char szBuf[32];
            if (item.size >= 1024 * 1024) {
                snprintf(szBuf, sizeof(szBuf), "%.1f MB", static_cast<double>(item.size) / (1024.0 * 1024.0));
            } else {
                snprintf(szBuf, sizeof(szBuf), "%u KB", static_cast<unsigned int>(item.size / 1024));
            }
            lv_label_set_text(lblSize, szBuf);
            lv_obj_set_style_text_color(lblSize, DefaultTheme::getMutedTextColor(), 0);
            lv_obj_set_style_text_font(lblSize, &lv_font_montserrat_12, 0);
        }

        struct PickerCtx {
            FlasherView* view;
            cbdos::storage::FileEntry entry;
        };
        auto* ctx = new PickerCtx{this, item};
        lv_obj_set_user_data(btnItem, ctx);
        lv_obj_add_event_cb(btnItem, pickerItemClickCb, LV_EVENT_CLICKED, nullptr);
        lv_obj_add_event_cb(btnItem, [](lv_event_t* e) {
            auto* p = static_cast<PickerCtx*>(lv_event_get_user_data(e));
            delete p;
        }, LV_EVENT_DELETE, ctx);
    }
}

void FlasherView::pickFileBtnCb(lv_event_t* e) {
    (void)e;
    auto* view = s_activeFlasherView;
    if (!view) return;
    std::string start = view->m_currentConfig.binPath;
    if (start.empty()) start = "/sdcard";
    size_t lastSlash = start.rfind('/');
    if (lastSlash != std::string::npos && lastSlash > 0) {
        start = start.substr(0, lastSlash);
    }
    view->openFilePickerModal(start);
}

void FlasherView::pickerCloseBtnCb(lv_event_t* e) {
    (void)e;
    auto* view = s_activeFlasherView;
    if (view) view->closeFilePickerModal();
}

void FlasherView::pickerUpBtnCb(lv_event_t* e) {
    (void)e;
    auto* view = s_activeFlasherView;
    if (!view) return;
    if (view->m_pickerPath == "/sdcard" || view->m_pickerPath == "/" || view->m_pickerPath.empty()) {
        return;
    }
    size_t lastSlash = view->m_pickerPath.rfind('/');
    if (lastSlash != std::string::npos && lastSlash > 0) {
        view->m_pickerPath = view->m_pickerPath.substr(0, lastSlash);
    } else {
        view->m_pickerPath = "/sdcard";
    }
    view->renderPickerFileList();
}

void FlasherView::pickerItemClickCb(lv_event_t* e) {
    lv_obj_t* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!btn) return;
    struct PickerCtx {
        FlasherView* view;
        cbdos::storage::FileEntry entry;
    };
    auto* ctx = static_cast<PickerCtx*>(lv_obj_get_user_data(btn));
    if (!ctx || !ctx->view) return;

    FlasherView* view = ctx->view;
    if (ctx->entry.isDirectory) {
        if (view->m_pickerPath == "/" || view->m_pickerPath.empty()) {
            view->m_pickerPath = "/" + ctx->entry.name;
        } else {
            view->m_pickerPath = view->m_pickerPath + "/" + ctx->entry.name;
        }
        view->renderPickerFileList();
    } else {
        std::string fullPath = view->m_pickerPath;
        if (fullPath.back() != '/') fullPath += "/";
        fullPath += ctx->entry.name;

        view->m_currentConfig.binPath = fullPath;
        view->updateUIFromConfig();
        view->closeFilePickerModal();
    }
}

} // namespace ui
} // namespace cbdos

#endif // CBDOS_FEATURE_FLASHER
