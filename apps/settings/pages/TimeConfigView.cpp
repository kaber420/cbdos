#include "TimeConfigView.hpp"
#include "UIManager.hpp"
#include "themes/DefaultTheme.h"
#include "cbdos/config_manager.hpp"
#include "cbdos/time.hpp"
#include "cbdos/network.hpp"
#include "../lang.hpp"
#include <cstdio>
#include <cstring>
#include <ctime>

namespace cbdos {
namespace ui {

static const std::vector<TimeConfigView::TzPreset> s_tzPresets = {
    {"UTC-8:00 (Baja California / Tijuana - PST)", -28800},
    {"UTC-7:00 (Baja Calif. / Sonora / Chihuahua - PDT/MST)", -25200},
    {"UTC-6:00 (Centro de Mexico - CDMX, GDL, MTY)", -21600},
    {"UTC-5:00 (Sureste / Cancun / Bogota / EST)", -18000},
    {"UTC-4:00 (Caribe / La Paz / Santiago - AST)", -14400},
    {"UTC-3:00 (Argentina / Brasilia / Montevideo)", -10800},
    {"UTC+0:00 (GMT / Londres / Lisboa / UTC)", 0},
    {"UTC+1:00 (Espana / Madrid / Paris / Roma - CET)", 3600},
    {"UTC+2:00 (Atenas / El Cairo / Jerusalen - EET)", 7200},
    {"UTC+3:00 (Moscu / Riad / Estambul - MSK)", 10800},
    {"UTC+8:00 (China / Singapur / Hong Kong - CST)", 28800},
    {"UTC+9:00 (Japon / Tokio / Seul - JST)", 32400}
};

static const char* s_ntpServers[] = {
    "pool.ntp.org",
    "time.google.com",
    "time.cloudflare.com",
    "time.nist.gov",
    "time.windows.com"
};

const std::vector<TimeConfigView::TzPreset>& TimeConfigView::getTzPresets() {
    return s_tzPresets;
}

TimeConfigView::TimeConfigView()
    : BaseView(cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::CFG_DATETIME)),
      m_timeLabel(nullptr),
      m_dateLabel(nullptr),
      m_statusLabel(nullptr),
      m_rtcLabel(nullptr),
      m_tzDropdown(nullptr),
      m_dstSwitch(nullptr),
      m_ntpSwitch(nullptr),
      m_ntpDropdown(nullptr),
      m_dayDropdown(nullptr),
      m_monthDropdown(nullptr),
      m_yearDropdown(nullptr),
      m_hourDropdown(nullptr),
      m_minDropdown(nullptr),
      m_clockTimer(nullptr) {
}

void TimeConfigView::onDestroy() {
    if (m_clockTimer) {
        lv_timer_delete(m_clockTimer);
        m_clockTimer = nullptr;
    }
    BaseView::onDestroy();
}

void TimeConfigView::timer_cb(lv_timer_t* timer) {
    TimeConfigView* view = static_cast<TimeConfigView*>(lv_timer_get_user_data(timer));
    if (view) {
        view->updateClockDisplay();
    }
}

void TimeConfigView::updateClockDisplay() {
    if (!m_timeLabel || !lv_obj_is_valid(m_timeLabel)) return;

    char timeBuf[32];
    char dateBuf[32];
    cbdos::time::getFormattedTime(timeBuf, sizeof(timeBuf), "%H:%M:%S");
    cbdos::time::getFormattedDate(dateBuf, sizeof(dateBuf), "%d/%m/%Y");

    lv_label_set_text(m_timeLabel, timeBuf);
    if (m_dateLabel && lv_obj_is_valid(m_dateLabel)) {
        lv_label_set_text(m_dateLabel, dateBuf);
    }

    if (m_statusLabel && lv_obj_is_valid(m_statusLabel)) {
        if (cbdos::time::isSynced()) {
            cbdos::time::TimeSource src = cbdos::time::getSource();
            if (src == cbdos::time::TimeSource::SNTP) {
                lv_label_set_text_fmt(m_statusLabel, "%s %s", LV_SYMBOL_OK, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_ST_WIFI));
            } else if (src == cbdos::time::TimeSource::Tower) {
                lv_label_set_text_fmt(m_statusLabel, "%s %s", LV_SYMBOL_OK, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_ST_TOWER));
            } else if (src == cbdos::time::TimeSource::RTC) {
                lv_label_set_text_fmt(m_statusLabel, "%s %s", LV_SYMBOL_OK, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_ST_RTC));
            } else {
                lv_label_set_text_fmt(m_statusLabel, "%s %s", LV_SYMBOL_OK, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_ST_LOCAL));
            }
            lv_obj_set_style_text_color(m_statusLabel, lv_color_hex(0x10B981), 0); // Verde
        } else {
            lv_label_set_text_fmt(m_statusLabel, "%s %s", LV_SYMBOL_WARNING, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_ST_UNSYNC));
            lv_obj_set_style_text_color(m_statusLabel, lv_color_hex(0xF59E0B), 0); // Amarillo
        }
    }

    if (m_rtcLabel && lv_obj_is_valid(m_rtcLabel)) {
        using cbdos::apps::settings::lang::Key;
        using cbdos::apps::settings::lang::tr;
        if (!cbdos::time::hasRtc()) {
            lv_label_set_text(m_rtcLabel, tr(Key::TIME_RTC_NONE));
            lv_obj_set_style_text_color(m_rtcLabel, DefaultTheme::getMutedTextColor(), 0);
        } else {
            time_t rtcEpoch = 0;
            if (cbdos::time::readRtcEpoch(rtcEpoch)) {
                lv_label_set_text_fmt(m_rtcLabel, "%s %s", LV_SYMBOL_OK, tr(Key::TIME_RTC_OK));
                lv_obj_set_style_text_color(m_rtcLabel, lv_color_hex(0x10B981), 0);
            } else {
                lv_label_set_text_fmt(m_rtcLabel, "%s %s", LV_SYMBOL_WARNING, tr(Key::TIME_RTC_VLF));
                lv_obj_set_style_text_color(m_rtcLabel, lv_color_hex(0xF59E0B), 0);
            }
        }
    }
}

void TimeConfigView::save_btn_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        TimeConfigView* view = static_cast<TimeConfigView*>(lv_event_get_user_data(e));
        if (view) {
            view->saveAndApply();
        }
    }
}

void TimeConfigView::sync_btn_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        TimeConfigView* view = static_cast<TimeConfigView*>(lv_event_get_user_data(e));
        if (view) {
            view->saveAndApply();
            cbdos::time::syncNtp();
            UIManager::showToast("Forzando ciclo de sincronización...");
            view->updateClockDisplay();
        }
    }
}

void TimeConfigView::apply_manual_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        TimeConfigView* view = static_cast<TimeConfigView*>(lv_event_get_user_data(e));
        if (view) {
            view->applyManualDateTime();
        }
    }
}

static int daysInMonth(int year, int month) {
    static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 31;
    if (month == 2) {
        bool leap = ((year % 4 == 0) && (year % 100 != 0)) || (year % 400 == 0);
        return leap ? 29 : 28;
    }
    return kDays[month - 1];
}

void TimeConfigView::applyManualDateTime() {
    if (!m_dayDropdown || !m_monthDropdown || !m_yearDropdown ||
        !m_hourDropdown || !m_minDropdown) {
        return;
    }

    // Aplicar zona horaria y DST seleccionados para que mktime() use el TZ correcto
    TimeConfig cfg;
    ConfigManager::getInstance().loadTime(cfg);
    if (m_tzDropdown && lv_obj_is_valid(m_tzDropdown)) {
        uint32_t selIdx = lv_dropdown_get_selected(m_tzDropdown);
        if (selIdx < s_tzPresets.size()) {
            cfg.gmtOffsetSeconds = s_tzPresets[selIdx].offsetSec;
        }
    }
    if (m_dstSwitch && lv_obj_is_valid(m_dstSwitch)) {
        cfg.daylightOffsetSeconds = lv_obj_has_state(m_dstSwitch, LV_STATE_CHECKED) ? 3600 : 0;
    }
    ConfigManager::getInstance().saveTime(cfg);
    cbdos::time::setTimezone(cfg.gmtOffsetSeconds, cfg.daylightOffsetSeconds);

    int year = 2024 + static_cast<int>(lv_dropdown_get_selected(m_yearDropdown));
    int month = 1 + static_cast<int>(lv_dropdown_get_selected(m_monthDropdown));
    int day = 1 + static_cast<int>(lv_dropdown_get_selected(m_dayDropdown));
    int maxDay = daysInMonth(year, month);
    if (day > maxDay) {
        day = maxDay;
        lv_dropdown_set_selected(m_dayDropdown, static_cast<uint32_t>(day - 1));
    }
    int hour = static_cast<int>(lv_dropdown_get_selected(m_hourDropdown));
    int minute = static_cast<int>(lv_dropdown_get_selected(m_minDropdown));

    struct tm t = {};
    t.tm_year = year - 1900;
    t.tm_mon = month - 1;
    t.tm_mday = day;
    t.tm_hour = hour;
    t.tm_min = minute;
    t.tm_sec = 0;
    t.tm_isdst = -1;

    time_t ep = mktime(&t);
    if (ep < 1704067200) {
        return;
    }

    cbdos::time::setEpoch(ep, cbdos::time::TimeSource::Local);
    updateClockDisplay();

    using cbdos::apps::settings::lang::Key;
    using cbdos::apps::settings::lang::tr;
    UIManager::showToast(tr(cbdos::time::hasRtc() ? Key::TIME_MANUAL_APPLIED_RTC : Key::TIME_MANUAL_APPLIED));
}

void TimeConfigView::saveAndApply() {
    TimeConfig cfg;
    ConfigManager::getInstance().loadTime(cfg);

    // 1. Zona Horaria seleccionada
    if (m_tzDropdown && lv_obj_is_valid(m_tzDropdown)) {
        uint32_t selIdx = lv_dropdown_get_selected(m_tzDropdown);
        if (selIdx < s_tzPresets.size()) {
            cfg.gmtOffsetSeconds = s_tzPresets[selIdx].offsetSec;
        }
    }

    // 2. Horario de verano (DST)
    if (m_dstSwitch && lv_obj_is_valid(m_dstSwitch)) {
        bool dstEnabled = lv_obj_has_state(m_dstSwitch, LV_STATE_CHECKED);
        cfg.daylightOffsetSeconds = dstEnabled ? 3600 : 0;
    }

    // 3. Sincronización Automática NTP
    if (m_ntpSwitch && lv_obj_is_valid(m_ntpSwitch)) {
        cfg.enabled = lv_obj_has_state(m_ntpSwitch, LV_STATE_CHECKED);
    }

    // 4. Servidor NTP
    if (m_ntpDropdown && lv_obj_is_valid(m_ntpDropdown)) {
        uint32_t ntpIdx = lv_dropdown_get_selected(m_ntpDropdown);
        if (ntpIdx < sizeof(s_ntpServers) / sizeof(s_ntpServers[0])) {
            cfg.ntpServer = s_ntpServers[ntpIdx];
        }
    }

    // Guardar en NVS y aplicar
    ConfigManager::getInstance().saveTime(cfg);
    cbdos::time::setAutoSyncEnabled(cfg.enabled);
    cbdos::time::setTimezone(cfg.gmtOffsetSeconds, cfg.daylightOffsetSeconds);
    if (cfg.enabled && cbdos::network::isConnected()) {
        cbdos::time::syncNtp();
    }
    updateClockDisplay();
    UIManager::showToast("Zona horaria y NTP guardados");
}

bool TimeConfigView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    // Contenedor principal scrollable
    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_container, 8, 0);
    lv_obj_set_style_pad_bottom(m_container, 24, 0);
    lv_obj_set_style_pad_row(m_container, 10, 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_scrollbar_mode(m_container, LV_SCROLLBAR_MODE_AUTO);

    // Cargar configuración actual
    TimeConfig cfg;
    ConfigManager::getInstance().loadTime(cfg);

    // ──────────────────────────────────────────────────────────
    // 1. Tarjeta Reloj en Tiempo Real
    // ──────────────────────────────────────────────────────────
    lv_obj_t* clockCard = lv_obj_create(m_container);
    lv_obj_set_width(clockCard, lv_pct(100));
    DefaultTheme::applyRaisedCard(clockCard, 14);
    lv_obj_set_flex_flow(clockCard, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(clockCard, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(clockCard, 12, 0);
    lv_obj_set_style_pad_row(clockCard, 4, 0);

    m_timeLabel = lv_label_create(clockCard);
    lv_obj_set_style_text_font(m_timeLabel, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(m_timeLabel, DefaultTheme::getPrimaryAccent(), 0);

    m_dateLabel = lv_label_create(clockCard);
    lv_obj_set_style_text_font(m_dateLabel, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(m_dateLabel, DefaultTheme::getTextColor(), 0);

    m_statusLabel = lv_label_create(clockCard);
    lv_obj_set_style_text_font(m_statusLabel, &lv_font_montserrat_12, 0);
    lv_obj_set_style_margin_top(m_statusLabel, 4, 0);

    m_rtcLabel = lv_label_create(clockCard);
    lv_obj_set_style_text_font(m_rtcLabel, &lv_font_montserrat_12, 0);

    updateClockDisplay();

    // ──────────────────────────────────────────────────────────
    // 1b. Ajuste Manual de Fecha y Hora (escribe también al RTC)
    // ──────────────────────────────────────────────────────────
    lv_obj_t* manualLabel = lv_label_create(m_container);
    lv_label_set_text(manualLabel, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_MANUAL_TITLE));
    lv_obj_set_style_text_color(manualLabel, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(manualLabel, &lv_font_montserrat_14, 0);
    lv_obj_set_style_margin_top(manualLabel, 4, 0);

    lv_obj_t* manualCard = lv_obj_create(m_container);
    lv_obj_set_width(manualCard, lv_pct(100));
    lv_obj_set_height(manualCard, LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(manualCard, 12);
    lv_obj_set_flex_flow(manualCard, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(manualCard, 10, 0);
    lv_obj_set_style_pad_row(manualCard, 8, 0);

    int initYear = 2026, initMonth = 1, initDay = 1, initHour = 12, initMin = 0;
    if (cbdos::time::isSynced()) {
        time_t nowEp = cbdos::time::getEpoch();
        struct tm nowTm = {};
        if (localtime_r(&nowEp, &nowTm)) {
            initYear = nowTm.tm_year + 1900;
            initMonth = nowTm.tm_mon + 1;
            initDay = nowTm.tm_mday;
            initHour = nowTm.tm_hour;
            initMin = nowTm.tm_min;
        }
    }
    if (initYear < 2024) initYear = 2024;
    if (initYear > 2035) initYear = 2035;

    auto makeNumericOptions = [](int start, int end, const char* fmt) -> std::string {
        std::string opts;
        char num[16];
        for (int v = start; v <= end; ++v) {
            if (v > start) opts += "\n";
            snprintf(num, sizeof(num), fmt, v);
            opts += num;
        }
        return opts;
    };

    lv_obj_t* dateRow = lv_obj_create(manualCard);
    lv_obj_set_width(dateRow, lv_pct(100));
    lv_obj_set_height(dateRow, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(dateRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(dateRow, 0, 0);
    lv_obj_set_style_pad_all(dateRow, 0, 0);
    lv_obj_set_style_pad_column(dateRow, 6, 0);
    lv_obj_set_flex_flow(dateRow, LV_FLEX_FLOW_ROW);

    m_dayDropdown = lv_dropdown_create(dateRow);
    lv_dropdown_set_options(m_dayDropdown, makeNumericOptions(1, 31, "%02d").c_str());
    lv_dropdown_set_selected(m_dayDropdown, static_cast<uint32_t>(initDay - 1));
    lv_obj_set_flex_grow(m_dayDropdown, 1);

    m_monthDropdown = lv_dropdown_create(dateRow);
    lv_dropdown_set_options(m_monthDropdown, makeNumericOptions(1, 12, "%02d").c_str());
    lv_dropdown_set_selected(m_monthDropdown, static_cast<uint32_t>(initMonth - 1));
    lv_obj_set_flex_grow(m_monthDropdown, 1);

    m_yearDropdown = lv_dropdown_create(dateRow);
    lv_dropdown_set_options(m_yearDropdown, makeNumericOptions(2024, 2035, "%04d").c_str());
    lv_dropdown_set_selected(m_yearDropdown, static_cast<uint32_t>(initYear - 2024));
    lv_obj_set_flex_grow(m_yearDropdown, 1);

    lv_obj_t* timeRow = lv_obj_create(manualCard);
    lv_obj_set_width(timeRow, lv_pct(100));
    lv_obj_set_height(timeRow, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(timeRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(timeRow, 0, 0);
    lv_obj_set_style_pad_all(timeRow, 0, 0);
    lv_obj_set_style_pad_column(timeRow, 6, 0);
    lv_obj_set_flex_flow(timeRow, LV_FLEX_FLOW_ROW);

    m_hourDropdown = lv_dropdown_create(timeRow);
    lv_dropdown_set_options(m_hourDropdown, makeNumericOptions(0, 23, "%02d").c_str());
    lv_dropdown_set_selected(m_hourDropdown, static_cast<uint32_t>(initHour));
    lv_obj_set_flex_grow(m_hourDropdown, 1);

    m_minDropdown = lv_dropdown_create(timeRow);
    lv_dropdown_set_options(m_minDropdown, makeNumericOptions(0, 59, "%02d").c_str());
    lv_dropdown_set_selected(m_minDropdown, static_cast<uint32_t>(initMin));
    lv_obj_set_flex_grow(m_minDropdown, 1);

    lv_obj_t* applyManualBtn = lv_button_create(manualCard);
    lv_obj_set_width(applyManualBtn, lv_pct(100));
    lv_obj_set_height(applyManualBtn, 44);
    DefaultTheme::applyButton(applyManualBtn, 12);
    lv_obj_add_event_cb(applyManualBtn, apply_manual_btn_cb, LV_EVENT_CLICKED, this);

    lv_obj_t* applyManualLbl = lv_label_create(applyManualBtn);
    lv_label_set_text_fmt(applyManualLbl, "%s %s", LV_SYMBOL_OK,
                          cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_MANUAL_APPLY));
    lv_obj_set_style_text_color(applyManualLbl, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(applyManualLbl, &lv_font_montserrat_14, 0);
    lv_obj_center(applyManualLbl);

    // ──────────────────────────────────────────────────────────
    // 2. Selector de Zona Horaria
    // ──────────────────────────────────────────────────────────
    lv_obj_t* tzLabel = lv_label_create(m_container);
    lv_label_set_text(tzLabel, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_TZ));
    lv_obj_set_style_text_color(tzLabel, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(tzLabel, &lv_font_montserrat_14, 0);
    lv_obj_set_style_margin_top(tzLabel, 4, 0);

    m_tzDropdown = lv_dropdown_create(m_container);
    lv_obj_set_width(m_tzDropdown, lv_pct(100));
    DefaultTheme::applyRaisedCard(m_tzDropdown, 12);
    lv_obj_set_style_pad_ver(m_tzDropdown, 10, 0);
    lv_obj_set_style_text_font(m_tzDropdown, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(m_tzDropdown, DefaultTheme::getTextColor(), 0);

    std::string tzOptionsStr;
    uint32_t selectedTzIdx = 2; // Por defecto UTC-6
    for (size_t i = 0; i < s_tzPresets.size(); i++) {
        if (i > 0) tzOptionsStr += "\n";
        tzOptionsStr += s_tzPresets[i].name;
        if (s_tzPresets[i].offsetSec == cfg.gmtOffsetSeconds) {
            selectedTzIdx = i;
        }
    }
    lv_dropdown_set_options(m_tzDropdown, tzOptionsStr.c_str());
    lv_dropdown_set_selected(m_tzDropdown, selectedTzIdx);

    // ──────────────────────────────────────────────────────────
    // 3. Tarjeta de Horario de Verano (DST)
    // ──────────────────────────────────────────────────────────
    lv_obj_t* dstCard = lv_obj_create(m_container);
    lv_obj_set_width(dstCard, lv_pct(100));
    lv_obj_set_height(dstCard, 52);
    DefaultTheme::applyRaisedCard(dstCard, 12);
    lv_obj_set_flex_flow(dstCard, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(dstCard, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(dstCard, 14, 0);
    lv_obj_set_style_pad_ver(dstCard, 6, 0);

    lv_obj_t* dstTextCont = lv_obj_create(dstCard);
    lv_obj_set_flex_grow(dstTextCont, 1);
    lv_obj_set_style_bg_opa(dstTextCont, 0, 0);
    lv_obj_set_style_border_width(dstTextCont, 0, 0);
    lv_obj_set_flex_flow(dstTextCont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(dstTextCont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_all(dstTextCont, 0, 0);
    lv_obj_remove_flag(dstTextCont, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* dstTitle = lv_label_create(dstTextCont);
    lv_label_set_text(dstTitle, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_DST));
    lv_obj_set_style_text_color(dstTitle, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(dstTitle, &lv_font_montserrat_14, 0);

    lv_obj_t* dstSub = lv_label_create(dstTextCont);
    lv_label_set_text(dstSub, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_DST_SUB));
    lv_obj_set_style_text_color(dstSub, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(dstSub, &lv_font_montserrat_12, 0);

    m_dstSwitch = lv_switch_create(dstCard);
    if (cfg.daylightOffsetSeconds > 0) {
        lv_obj_add_state(m_dstSwitch, LV_STATE_CHECKED);
    } else {
        lv_obj_remove_state(m_dstSwitch, LV_STATE_CHECKED);
    }

    // ──────────────────────────────────────────────────────────
    // 4. Tarjeta de Sincronización Automática NTP
    // ──────────────────────────────────────────────────────────
    lv_obj_t* ntpCard = lv_obj_create(m_container);
    lv_obj_set_width(ntpCard, lv_pct(100));
    lv_obj_set_height(ntpCard, 52);
    DefaultTheme::applyRaisedCard(ntpCard, 12);
    lv_obj_set_flex_flow(ntpCard, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ntpCard, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(ntpCard, 14, 0);
    lv_obj_set_style_pad_ver(ntpCard, 6, 0);

    lv_obj_t* ntpTextCont = lv_obj_create(ntpCard);
    lv_obj_set_flex_grow(ntpTextCont, 1);
    lv_obj_set_style_bg_opa(ntpTextCont, 0, 0);
    lv_obj_set_style_border_width(ntpTextCont, 0, 0);
    lv_obj_set_flex_flow(ntpTextCont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(ntpTextCont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_all(ntpTextCont, 0, 0);
    lv_obj_remove_flag(ntpTextCont, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* ntpTitle = lv_label_create(ntpTextCont);
    lv_label_set_text(ntpTitle, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_NTP));
    lv_obj_set_style_text_color(ntpTitle, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(ntpTitle, &lv_font_montserrat_14, 0);

    lv_obj_t* ntpSub = lv_label_create(ntpTextCont);
    lv_label_set_text(ntpSub, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_NTP_SUB));
    lv_obj_set_style_text_color(ntpSub, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(ntpSub, &lv_font_montserrat_12, 0);

    m_ntpSwitch = lv_switch_create(ntpCard);
    if (cfg.enabled) {
        lv_obj_add_state(m_ntpSwitch, LV_STATE_CHECKED);
    } else {
        lv_obj_remove_state(m_ntpSwitch, LV_STATE_CHECKED);
    }

    // ──────────────────────────────────────────────────────────
    // 5. Selector de Servidor NTP
    // ──────────────────────────────────────────────────────────
    lv_obj_t* ntpLabel = lv_label_create(m_container);
    lv_label_set_text(ntpLabel, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_NTP_SRV));
    lv_obj_set_style_text_color(ntpLabel, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(ntpLabel, &lv_font_montserrat_14, 0);

    m_ntpDropdown = lv_dropdown_create(m_container);
    lv_obj_set_width(m_ntpDropdown, lv_pct(100));
    DefaultTheme::applyRaisedCard(m_ntpDropdown, 12);
    lv_obj_set_style_pad_ver(m_ntpDropdown, 10, 0);
    lv_obj_set_style_text_font(m_ntpDropdown, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(m_ntpDropdown, DefaultTheme::getTextColor(), 0);

    std::string ntpOptionsStr;
    uint32_t selectedNtpIdx = 0;
    size_t ntpCount = sizeof(s_ntpServers) / sizeof(s_ntpServers[0]);
    for (size_t i = 0; i < ntpCount; i++) {
        if (i > 0) ntpOptionsStr += "\n";
        ntpOptionsStr += s_ntpServers[i];
        if (cfg.ntpServer == s_ntpServers[i]) {
            selectedNtpIdx = i;
        }
    }
    lv_dropdown_set_options(m_ntpDropdown, ntpOptionsStr.c_str());
    lv_dropdown_set_selected(m_ntpDropdown, selectedNtpIdx);

    // ──────────────────────────────────────────────────────────
    // 6. Botones de Acción
    // ──────────────────────────────────────────────────────────
    lv_obj_t* saveBtn = lv_button_create(m_container);
    lv_obj_set_width(saveBtn, lv_pct(100));
    lv_obj_set_height(saveBtn, 48);
    DefaultTheme::applyButton(saveBtn, 14);
    lv_obj_set_style_bg_color(saveBtn, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_add_event_cb(saveBtn, save_btn_cb, LV_EVENT_CLICKED, this);

    lv_obj_t* saveLbl = lv_label_create(saveBtn);
    lv_label_set_text_fmt(saveLbl, "%s %s", LV_SYMBOL_SAVE, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_SAVE));
    lv_obj_set_style_text_color(saveLbl, lv_color_white(), 0);
    lv_obj_set_style_text_font(saveLbl, &lv_font_montserrat_14, 0);
    lv_obj_center(saveLbl);

    lv_obj_t* syncBtn = lv_button_create(m_container);
    lv_obj_set_width(syncBtn, lv_pct(100));
    lv_obj_set_height(syncBtn, 48);
    DefaultTheme::applyButton(syncBtn, 14);
    lv_obj_add_event_cb(syncBtn, sync_btn_cb, LV_EVENT_CLICKED, this);

    lv_obj_t* syncLbl = lv_label_create(syncBtn);
    lv_label_set_text_fmt(syncLbl, "%s %s", LV_SYMBOL_REFRESH, cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::TIME_SYNC_NOW));
    lv_obj_set_style_text_color(syncLbl, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(syncLbl, &lv_font_montserrat_14, 0);
    lv_obj_center(syncLbl);

    // Timer periódico de 1 segundo para actualizar la hora en pantalla
    m_clockTimer = lv_timer_create(timer_cb, 1000, this);

    return true;
}

} // namespace ui
} // namespace cbdos
