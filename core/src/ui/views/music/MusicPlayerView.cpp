#include "MusicPlayerView.hpp"
#include "MusicPlayerLanguage.hpp"
#include "cbdos/audio.hpp"
#include "cbdos/storage.hpp"
#include "cbdos/display.hpp"
#include "cbdos/language.hpp"
#include "../UIManager.hpp"
#include "../themes/DefaultTheme.h"
#include <src/misc/cache/instance/lv_image_cache.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <algorithm>
#include <cctype>

namespace cbdos {
namespace ui {

namespace {

std::string formatTimeMmSs(uint32_t sec) {
    uint32_t m = sec / 60;
    uint32_t s = sec % 60;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02lu:%02lu", (unsigned long)m, (unsigned long)s);
    return std::string(buf);
}

std::string normalizePathKey(const std::string& p) {
    if (p.rfind("/sdcard/", 0) == 0) {
        return p.substr(8);
    }
    if (p.rfind("/sd/", 0) == 0) {
        return p.substr(4);
    }
    return p;
}

} // namespace

MusicPlayerView::MusicPlayerView()
    : BaseView(cbdos::music::lang::tr(cbdos::music::lang::Str::TITLE)) {
}

bool MusicPlayerView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    scanAudioFilesSD();
    m_currentTrackIndex = -1;
    m_hasCover = false;
    m_isSeeking = false;
    m_lastSliderTotal = 0;
    m_eqPhase = 0;

    // 1. HeaderBar limpio (sin accion derecha extra)
    UIManager::getInstance().getHeaderBar().clearRightAction();
    UIManager::getInstance().getHeaderBar().showWifi(false);

    const auto caps = cbdos::display::getCapabilities();
    const bool landscape = cbdos::display::isLandscape();
    const bool largeScreen = (std::max(caps.width, caps.height) >= 600);

    m_coverSize = landscape
        ? (largeScreen ? 140 : 100)
        : (largeScreen ? 96 : 76);

    // 2. Contenedor raiz responsive (Column en Portrait, Row en Landscape)
    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 8, 0);
    lv_obj_set_style_pad_row(m_container, 8, 0);
    lv_obj_set_style_pad_column(m_container, 8, 0);
    lv_obj_set_flex_flow(m_container, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
    DefaultTheme::disableScroll(m_container);

    // 3. Panel del Reproductor (siempre visible)
    m_playerCard = lv_obj_create(m_container);
    if (landscape) {
        lv_obj_set_size(m_playerCard, LV_PCT(46), LV_PCT(100));
        lv_obj_set_flex_align(m_playerCard, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    } else {
        lv_obj_set_size(m_playerCard, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_align(m_playerCard, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    }
    DefaultTheme::applyRaisedCard(m_playerCard, 16);
    lv_obj_set_flex_flow(m_playerCard, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_playerCard, landscape ? 12 : 10, 0);
    lv_obj_set_style_pad_row(m_playerCard, landscape ? 10 : 6, 0);
    DefaultTheme::disableScroll(m_playerCard);

    // Helper para crear caja de caratula + placeholder con barras de ecualizador
    auto createCoverBox = [this, largeScreen](lv_obj_t* host) {
        m_coverBox = lv_obj_create(host);
        lv_obj_set_size(m_coverBox, m_coverSize, m_coverSize);
        DefaultTheme::applySunkenCard(m_coverBox, 12);
        lv_obj_set_style_pad_all(m_coverBox, 0, 0);
        lv_obj_set_style_clip_corner(m_coverBox, true, 0);
        lv_obj_set_style_border_width(m_coverBox, 1, 0);
        lv_obj_set_style_border_color(m_coverBox, DefaultTheme::getPrimaryAccent(), 0);
        lv_obj_set_style_border_opa(m_coverBox, LV_OPA_30, 0);
        DefaultTheme::disableScroll(m_coverBox);

        m_coverImg = lv_image_create(m_coverBox);
        lv_obj_center(m_coverImg);
        lv_obj_add_flag(m_coverImg, LV_OBJ_FLAG_HIDDEN);

        m_placeholderBox = lv_obj_create(m_coverBox);
        lv_obj_set_size(m_placeholderBox, LV_PCT(100), LV_PCT(100));
        lv_obj_set_style_bg_opa(m_placeholderBox, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(m_placeholderBox, 0, 0);
        lv_obj_set_style_pad_all(m_placeholderBox, 6, 0);
        lv_obj_set_flex_flow(m_placeholderBox, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(m_placeholderBox, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(m_placeholderBox, 6, 0);
        DefaultTheme::disableScroll(m_placeholderBox);

        lv_obj_t* musicIcon = lv_label_create(m_placeholderBox);
        lv_label_set_text(musicIcon, LV_SYMBOL_AUDIO);
        lv_obj_set_style_text_color(musicIcon, DefaultTheme::getPrimaryAccent(), 0);
        lv_obj_set_style_text_font(musicIcon, largeScreen ? &lv_font_montserrat_24 : &lv_font_montserrat_16, 0);

        lv_obj_t* eqRow = lv_obj_create(m_placeholderBox);
        lv_obj_set_size(eqRow, LV_SIZE_CONTENT, 18);
        lv_obj_set_style_bg_opa(eqRow, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(eqRow, 0, 0);
        lv_obj_set_style_pad_all(eqRow, 0, 0);
        lv_obj_set_style_pad_column(eqRow, 4, 0);
        lv_obj_set_flex_flow(eqRow, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(eqRow, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
        DefaultTheme::disableScroll(eqRow);

        for (int i = 0; i < 4; i++) {
            m_eqBars[i] = lv_obj_create(eqRow);
            lv_obj_set_size(m_eqBars[i], 5, 4);
            lv_obj_set_style_bg_color(m_eqBars[i], DefaultTheme::getPrimaryAccent(), 0);
            lv_obj_set_style_bg_opa(m_eqBars[i], LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(m_eqBars[i], 0, 0);
            lv_obj_set_style_radius(m_eqBars[i], 2, 0);
            DefaultTheme::disableScroll(m_eqBars[i]);
        }
    };

    if (landscape) {
        createCoverBox(m_playerCard);

        m_titleLabel = lv_label_create(m_playerCard);
        lv_label_set_text(m_titleLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::SELECT_TRACK));
        lv_obj_set_style_text_font(m_titleLabel, largeScreen ? &lv_font_montserrat_16 : &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(m_titleLabel, DefaultTheme::getTextColor(), 0);
        lv_label_set_long_mode(m_titleLabel, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_width(m_titleLabel, LV_PCT(96));
        lv_obj_set_style_text_align(m_titleLabel, LV_TEXT_ALIGN_CENTER, 0);

        m_artistLabel = lv_label_create(m_playerCard);
        lv_label_set_text(m_artistLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::UNKNOWN_ARTIST));
        lv_obj_set_style_text_font(m_artistLabel, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(m_artistLabel, DefaultTheme::getMutedTextColor(), 0);
        lv_label_set_long_mode(m_artistLabel, LV_LABEL_LONG_DOT);
        lv_obj_set_width(m_artistLabel, LV_PCT(96));
        lv_obj_set_style_text_align(m_artistLabel, LV_TEXT_ALIGN_CENTER, 0);

        m_statusLabel = lv_label_create(m_playerCard);
        lv_label_set_text(m_statusLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::READY));
        lv_obj_set_style_text_font(m_statusLabel, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(m_statusLabel, DefaultTheme::getPrimaryAccent(), 0);
    } else {
        lv_obj_t* topRow = lv_obj_create(m_playerCard);
        lv_obj_set_size(topRow, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(topRow, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(topRow, 0, 0);
        lv_obj_set_style_pad_all(topRow, 0, 0);
        lv_obj_set_style_pad_column(topRow, 10, 0);
        lv_obj_set_flex_flow(topRow, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(topRow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        DefaultTheme::disableScroll(topRow);

        createCoverBox(topRow);

        lv_obj_t* infoCol = lv_obj_create(topRow);
        lv_obj_set_flex_grow(infoCol, 1);
        lv_obj_set_height(infoCol, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(infoCol, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(infoCol, 0, 0);
        lv_obj_set_style_pad_all(infoCol, 0, 0);
        lv_obj_set_style_pad_row(infoCol, 4, 0);
        lv_obj_set_flex_flow(infoCol, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(infoCol, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        DefaultTheme::disableScroll(infoCol);

        m_titleLabel = lv_label_create(infoCol);
        lv_label_set_text(m_titleLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::SELECT_TRACK));
        lv_obj_set_style_text_font(m_titleLabel, largeScreen ? &lv_font_montserrat_16 : &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(m_titleLabel, DefaultTheme::getTextColor(), 0);
        lv_label_set_long_mode(m_titleLabel, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_width(m_titleLabel, LV_PCT(100));

        m_artistLabel = lv_label_create(infoCol);
        lv_label_set_text(m_artistLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::UNKNOWN_ARTIST));
        lv_obj_set_style_text_font(m_artistLabel, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(m_artistLabel, DefaultTheme::getMutedTextColor(), 0);
        lv_label_set_long_mode(m_artistLabel, LV_LABEL_LONG_DOT);
        lv_obj_set_width(m_artistLabel, LV_PCT(100));

        m_statusLabel = lv_label_create(infoCol);
        lv_label_set_text(m_statusLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::READY));
        lv_obj_set_style_text_font(m_statusLabel, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(m_statusLabel, DefaultTheme::getPrimaryAccent(), 0);
    }

    // Barra de progreso interactiva + tiempos mm:ss
    lv_obj_t* progCol = lv_obj_create(m_playerCard);
    lv_obj_set_size(progCol, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(progCol, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(progCol, 0, 0);
    lv_obj_set_style_pad_all(progCol, 0, 0);
    lv_obj_set_style_pad_row(progCol, 2, 0);
    lv_obj_set_flex_flow(progCol, LV_FLEX_FLOW_COLUMN);
    DefaultTheme::disableScroll(progCol);

    m_progressSlider = lv_slider_create(progCol);
    lv_obj_set_width(m_progressSlider, LV_PCT(100));
    lv_obj_set_height(m_progressSlider, 8);
    lv_slider_set_range(m_progressSlider, 0, 100);
    lv_slider_set_value(m_progressSlider, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(m_progressSlider, lv_color_hex(0x2B3040), LV_PART_MAIN);
    lv_obj_set_style_bg_color(m_progressSlider, DefaultTheme::getPrimaryAccent(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(m_progressSlider, DefaultTheme::getPrimaryAccent(), LV_PART_KNOB);
    lv_obj_set_style_pad_all(m_progressSlider, 3, LV_PART_KNOB);
    lv_obj_add_event_cb(m_progressSlider, sliderEventCb, LV_EVENT_ALL, this);

    lv_obj_t* timeRow = lv_obj_create(progCol);
    lv_obj_set_size(timeRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(timeRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(timeRow, 0, 0);
    lv_obj_set_style_pad_all(timeRow, 0, 0);
    lv_obj_set_flex_flow(timeRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(timeRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(timeRow);

    m_timeCurLabel = lv_label_create(timeRow);
    lv_label_set_text(m_timeCurLabel, "00:00");
    lv_obj_set_style_text_font(m_timeCurLabel, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_timeCurLabel, DefaultTheme::getMutedTextColor(), 0);

    m_timeTotalLabel = lv_label_create(timeRow);
    lv_label_set_text(m_timeTotalLabel, "00:00");
    lv_obj_set_style_text_font(m_timeTotalLabel, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_timeTotalLabel, DefaultTheme::getMutedTextColor(), 0);

    // Fila de controles [ ◀◀ ] [ ▶ / ❚❚ ] [ ▶▶ ]
    lv_obj_t* ctrlRow = lv_obj_create(m_playerCard);
    lv_obj_set_size(ctrlRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(ctrlRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ctrlRow, 0, 0);
    lv_obj_set_style_pad_all(ctrlRow, 2, 0);
    lv_obj_set_flex_flow(ctrlRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ctrlRow, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(ctrlRow, largeScreen ? 20 : 14, 0);
    DefaultTheme::disableScroll(ctrlRow);

    const int32_t sideBtnSize = largeScreen ? 46 : 40;
    const int32_t playBtnSize = largeScreen ? 56 : 48;

    lv_obj_t* prevBtn = lv_button_create(ctrlRow);
    lv_obj_set_size(prevBtn, sideBtnSize, sideBtnSize);
    DefaultTheme::applyButton(prevBtn, sideBtnSize / 2);
    lv_obj_add_event_cb(prevBtn, prevTrackCb, LV_EVENT_CLICKED, this);
    lv_obj_t* prevLbl = lv_label_create(prevBtn);
    lv_label_set_text(prevLbl, LV_SYMBOL_PREV);
    lv_obj_set_style_text_font(prevLbl, &lv_font_montserrat_14, 0);
    lv_obj_center(prevLbl);

    m_playBtn = lv_button_create(ctrlRow);
    lv_obj_set_size(m_playBtn, playBtnSize, playBtnSize);
    DefaultTheme::applyButton(m_playBtn, playBtnSize / 2);
    lv_obj_set_style_bg_color(m_playBtn, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_set_style_bg_opa(m_playBtn, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(m_playBtn, playPauseCb, LV_EVENT_CLICKED, this);

    m_playBtnLabel = lv_label_create(m_playBtn);
    lv_label_set_text(m_playBtnLabel, LV_SYMBOL_PLAY);
    lv_obj_set_style_text_color(m_playBtnLabel, lv_color_hex(0x000000), 0);
    lv_obj_set_style_text_font(m_playBtnLabel, &lv_font_montserrat_24, 0);
    lv_obj_center(m_playBtnLabel);

    lv_obj_t* nextBtn = lv_button_create(ctrlRow);
    lv_obj_set_size(nextBtn, sideBtnSize, sideBtnSize);
    DefaultTheme::applyButton(nextBtn, sideBtnSize / 2);
    lv_obj_add_event_cb(nextBtn, nextTrackCb, LV_EVENT_CLICKED, this);
    lv_obj_t* nextLbl = lv_label_create(nextBtn);
    lv_label_set_text(nextLbl, LV_SYMBOL_NEXT);
    lv_obj_set_style_text_font(nextLbl, &lv_font_montserrat_14, 0);
    lv_obj_center(nextLbl);

    // 4. Panel de Lista de Canciones (siempre visible, ocupa el espacio restante)
    m_listContainer = lv_obj_create(m_container);
    lv_obj_set_flex_grow(m_listContainer, 1);
    if (landscape) {
        lv_obj_set_height(m_listContainer, LV_PCT(100));
    } else {
        lv_obj_set_width(m_listContainer, LV_PCT(100));
    }
    DefaultTheme::applyRaisedCard(m_listContainer, 16);
    lv_obj_set_flex_flow(m_listContainer, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_listContainer, 8, 0);
    lv_obj_set_style_pad_row(m_listContainer, 6, 0);
    lv_obj_add_flag(m_listContainer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(m_listContainer, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(m_listContainer, LV_SCROLLBAR_MODE_AUTO);

    renderPlaylist(m_listContainer);

    // 5. Sincronizar estado si ya hay una pista reproduciendose o en pausa
    syncFromAudioEngine();

    m_updateTimer = lv_timer_create(updateTimerCb, 250, this);
    return true;
}

void MusicPlayerView::onDestroy() {
    if (m_updateTimer) {
        lv_timer_delete(m_updateTimer);
        m_updateTimer = nullptr;
    }
    m_trackButtons.clear();
    m_coverBox = nullptr;
    m_coverImg = nullptr;
    m_placeholderBox = nullptr;
    for (int i = 0; i < 4; i++) {
        m_eqBars[i] = nullptr;
    }
    // No detenemos el audio: la pista continua reproduciendose en segundo plano.
    UIManager::getInstance().getHeaderBar().clearRightAction();
    UIManager::getInstance().getHeaderBar().showWifi(true);
    BaseView::onDestroy();
}

void MusicPlayerView::scanAudioFilesSD() {
    m_playlist.clear();

    auto checkAndAddFile = [this](const std::string& dir, const std::string& fname) {
        std::string lower = fname;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        if (lower.ends_with(".mp3") || lower.ends_with(".wav") || lower.ends_with(".aac") || lower.ends_with(".m4a")) {
            std::string fullPath = dir + "/" + fname;
            std::string displayName = fname;
            size_t dotPos = displayName.find_last_of('.');
            if (dotPos != std::string::npos) {
                displayName = displayName.substr(0, dotPos);
            }
            m_playlist.push_back({displayName, fullPath});
        }
    };

    auto rootEntries = cbdos::storage::listDir("/sdcard");
    for (const auto& entry : rootEntries) {
        if (!entry.isDirectory) {
            checkAndAddFile("/sdcard", entry.name);
        } else {
            std::string subDirPath = std::string("/sdcard/") + entry.name;
            auto subEntries = cbdos::storage::listDir(subDirPath.c_str());
            for (const auto& subEntry : subEntries) {
                if (!subEntry.isDirectory) {
                    checkAndAddFile(subDirPath, subEntry.name);
                }
            }
        }
    }
}

void MusicPlayerView::renderPlaylist(lv_obj_t* parent) {
    m_trackButtons.clear();

    if (m_playlist.empty()) {
        lv_obj_t* emptyLbl = lv_label_create(parent);
        lv_label_set_text(emptyLbl, cbdos::music::lang::tr(cbdos::music::lang::Str::EMPTY_SD));
        lv_obj_set_style_text_color(emptyLbl, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_align(emptyLbl, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_width(emptyLbl, LV_PCT(95));
        lv_obj_center(emptyLbl);
        return;
    }

    char countBuf[48];
    std::snprintf(countBuf, sizeof(countBuf),
                  cbdos::music::lang::tr(cbdos::music::lang::Str::TRACKS_COUNT),
                  static_cast<unsigned>(m_playlist.size()));
    lv_obj_t* countLbl = lv_label_create(parent);
    lv_label_set_text(countLbl, countBuf);
    lv_obj_set_style_text_font(countLbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(countLbl, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_pad_left(countLbl, 4, 0);

    for (size_t i = 0; i < m_playlist.size(); i++) {
        lv_obj_t* itemBtn = lv_button_create(parent);
        lv_obj_set_size(itemBtn, LV_PCT(100), 42);
        DefaultTheme::applyButton(itemBtn, 10);
        lv_obj_set_user_data(itemBtn, (void*)(intptr_t)i);
        lv_obj_add_event_cb(itemBtn, trackClickCb, LV_EVENT_CLICKED, this);
        lv_obj_set_style_pad_left(itemBtn, 10, 0);
        lv_obj_set_style_pad_right(itemBtn, 10, 0);
        lv_obj_set_style_pad_column(itemBtn, 8, 0);

        lv_obj_set_flex_flow(itemBtn, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(itemBtn, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t* icon = lv_label_create(itemBtn);
        lv_label_set_text(icon, LV_SYMBOL_AUDIO);
        lv_obj_set_style_text_color(icon, DefaultTheme::getPrimaryAccent(), 0);

        lv_obj_t* nameLbl = lv_label_create(itemBtn);
        lv_label_set_text(nameLbl, m_playlist[i].name.c_str());
        lv_obj_set_style_text_color(nameLbl, DefaultTheme::getTextColor(), 0);
        lv_obj_set_style_text_font(nameLbl, &lv_font_montserrat_14, 0);
        lv_label_set_long_mode(nameLbl, LV_LABEL_LONG_DOT);
        lv_obj_set_flex_grow(nameLbl, 1);

        m_trackButtons.push_back(itemBtn);
    }
}

void MusicPlayerView::highlightActiveTrack(int activeIndex, bool scrollToActive) {
    for (size_t i = 0; i < m_trackButtons.size(); i++) {
        lv_obj_t* btn = m_trackButtons[i];
        if (!btn || !lv_obj_is_valid(btn)) continue;

        bool isActive = (static_cast<int>(i) == activeIndex);
        if (isActive) {
            lv_obj_set_style_border_width(btn, 2, 0);
            lv_obj_set_style_border_color(btn, DefaultTheme::getPrimaryAccent(), 0);
            lv_obj_set_style_border_opa(btn, LV_OPA_COVER, 0);
            lv_obj_set_style_bg_color(btn, DefaultTheme::getPrimaryAccent(), 0);
            lv_obj_set_style_bg_opa(btn, LV_OPA_20, 0);
            if (scrollToActive) {
                lv_obj_scroll_to_view(btn, LV_ANIM_OFF);
            }
        } else {
            lv_obj_set_style_border_width(btn, 0, 0);
            lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, 0);
        }
    }
}

void MusicPlayerView::applyTrackMetadata(const cbdos::audio::TrackMetadata& meta, const std::string& fallbackTitle) {
    if (m_titleLabel) {
        const char* titleText = !meta.title.empty() ? meta.title.c_str() : fallbackTitle.c_str();
        lv_label_set_text(m_titleLabel, titleText);
    }
    if (m_artistLabel) {
        const char* artistText = !meta.artist.empty()
            ? meta.artist.c_str()
            : cbdos::music::lang::tr(cbdos::music::lang::Str::UNKNOWN_ARTIST);
        lv_label_set_text(m_artistLabel, artistText);
    }

    m_hasCover = false;
    if (meta.hasCover && !meta.coverLvglPath.empty() && m_coverImg && m_placeholderBox) {
        lv_image_cache_drop(meta.coverLvglPath.c_str());
        lv_image_set_src(m_coverImg, meta.coverLvglPath.c_str());

        if (meta.coverWidth > 0 && meta.coverHeight > 0) {
            uint32_t scaleW = (static_cast<uint32_t>(m_coverSize) * 256u) / meta.coverWidth;
            uint32_t scaleH = (static_cast<uint32_t>(m_coverSize) * 256u) / meta.coverHeight;
            uint32_t scale = std::max(scaleW, scaleH);
            if (scale < 16) scale = 16;
            if (scale > 1024) scale = 1024;
            lv_image_set_scale(m_coverImg, scale);
        } else {
            lv_image_set_scale(m_coverImg, 256);
        }

        lv_obj_center(m_coverImg);
        lv_obj_remove_flag(m_coverImg, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(m_placeholderBox, LV_OBJ_FLAG_HIDDEN);
        m_hasCover = true;
    } else if (m_coverImg && m_placeholderBox) {
        lv_obj_add_flag(m_coverImg, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(m_placeholderBox, LV_OBJ_FLAG_HIDDEN);
    }
}

void MusicPlayerView::syncFromAudioEngine() {
    if (!cbdos::audio::hasActiveTrack()) {
        highlightActiveTrack(-1, false);
        updateEqBars(false);
        return;
    }

    std::string activePath = cbdos::audio::getCurrentFilePath();
    std::string activeKey = normalizePathKey(activePath);

    int matchedIdx = -1;
    for (size_t i = 0; i < m_playlist.size(); i++) {
        if (m_playlist[i].path == activePath || normalizePathKey(m_playlist[i].path) == activeKey) {
            matchedIdx = static_cast<int>(i);
            break;
        }
    }

    m_currentTrackIndex = matchedIdx;
    highlightActiveTrack(m_currentTrackIndex, m_currentTrackIndex >= 0);

    cbdos::audio::TrackMetadata meta = cbdos::audio::getTrackMetadata();
    std::string fallbackTitle = (m_currentTrackIndex >= 0)
        ? m_playlist[m_currentTrackIndex].name
        : activeKey;
    applyTrackMetadata(meta, fallbackTitle);

    bool playing = cbdos::audio::isPlaying();
    bool paused = cbdos::audio::isPaused();
    if (m_playBtnLabel) {
        lv_label_set_text(m_playBtnLabel, playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    }
    if (m_statusLabel) {
        if (playing) {
            lv_label_set_text(m_statusLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::PLAYING));
        } else if (paused) {
            lv_label_set_text(m_statusLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::PAUSED));
        } else {
            lv_label_set_text(m_statusLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::READY));
        }
    }

    uint32_t cur = cbdos::audio::getCurrentTimeSec();
    uint32_t tot = cbdos::audio::getTotalTimeSec();
    updateTimeLabels(cur, tot);
    if (m_progressSlider && tot > 0) {
        lv_slider_set_range(m_progressSlider, 0, static_cast<int32_t>(tot));
        lv_slider_set_value(m_progressSlider, static_cast<int32_t>(std::min(cur, tot)), LV_ANIM_OFF);
        m_lastSliderTotal = tot;
    }

    updateEqBars(playing);
}

void MusicPlayerView::updateTimeLabels(uint32_t curSec, uint32_t totalSec) {
    if (m_timeCurLabel) {
        lv_label_set_text(m_timeCurLabel, formatTimeMmSs(curSec).c_str());
    }
    if (m_timeTotalLabel) {
        lv_label_set_text(m_timeTotalLabel, formatTimeMmSs(totalSec).c_str());
    }
}

void MusicPlayerView::updateEqBars(bool isPlaying) {
    if (m_hasCover) return;
    static const int32_t kPattern[4][4] = {
        { 8, 16, 11,  6 },
        { 15, 9, 17, 12 },
        { 11, 14, 7, 16 },
        { 6, 12, 15,  9 }
    };
    const uint32_t step = m_eqPhase & 3;
    for (int i = 0; i < 4; i++) {
        if (!m_eqBars[i] || !lv_obj_is_valid(m_eqBars[i])) continue;
        int32_t h = isPlaying ? kPattern[step][i] : 4;
        lv_obj_set_height(m_eqBars[i], h);
    }
    if (isPlaying) {
        m_eqPhase++;
    }
}

void MusicPlayerView::startTrack(int index) {
    if (index < 0 || index >= static_cast<int>(m_playlist.size())) return;
    m_currentTrackIndex = index;
    highlightActiveTrack(m_currentTrackIndex, true);

    if (!cbdos::audio::playFile(m_playlist[index].path.c_str())) {
        return;
    }

    cbdos::audio::TrackMetadata meta = cbdos::audio::getTrackMetadata();
    applyTrackMetadata(meta, m_playlist[index].name);

    if (m_statusLabel) {
        lv_label_set_text(m_statusLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::PLAYING));
    }
    if (m_playBtnLabel) {
        lv_label_set_text(m_playBtnLabel, LV_SYMBOL_PAUSE);
    }
    m_lastSliderTotal = 0;
    updateTimeLabels(0, cbdos::audio::getTotalTimeSec());
    if (m_progressSlider) {
        lv_slider_set_value(m_progressSlider, 0, LV_ANIM_OFF);
    }
    updateEqBars(true);
}

void MusicPlayerView::trackClickCb(lv_event_t* e) {
    MusicPlayerView* self = static_cast<MusicPlayerView*>(lv_event_get_user_data(e));
    lv_obj_t* btn = (lv_obj_t*)lv_event_get_target(e);
    if (!self || !btn) return;

    int idx = static_cast<int>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(btn)));
    self->startTrack(idx);
}

void MusicPlayerView::playPauseCb(lv_event_t* e) {
    MusicPlayerView* self = static_cast<MusicPlayerView*>(lv_event_get_user_data(e));
    if (!self) return;

    if (cbdos::audio::isPlaying()) {
        cbdos::audio::pause();
        if (self->m_playBtnLabel) lv_label_set_text(self->m_playBtnLabel, LV_SYMBOL_PLAY);
        if (self->m_statusLabel) lv_label_set_text(self->m_statusLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::PAUSED));
        self->updateEqBars(false);
    } else if (cbdos::audio::isPaused()) {
        cbdos::audio::resume();
        if (self->m_playBtnLabel) lv_label_set_text(self->m_playBtnLabel, LV_SYMBOL_PAUSE);
        if (self->m_statusLabel) lv_label_set_text(self->m_statusLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::PLAYING));
        self->updateEqBars(true);
    } else {
        if (self->m_currentTrackIndex >= 0) {
            self->startTrack(self->m_currentTrackIndex);
        } else if (!self->m_playlist.empty()) {
            self->startTrack(0);
        }
    }
}

void MusicPlayerView::prevTrackCb(lv_event_t* e) {
    MusicPlayerView* self = static_cast<MusicPlayerView*>(lv_event_get_user_data(e));
    if (!self || self->m_playlist.empty()) return;
    int base = (self->m_currentTrackIndex >= 0) ? self->m_currentTrackIndex : 0;
    int prev = (base - 1 + static_cast<int>(self->m_playlist.size())) % static_cast<int>(self->m_playlist.size());
    self->startTrack(prev);
}

void MusicPlayerView::nextTrackCb(lv_event_t* e) {
    MusicPlayerView* self = static_cast<MusicPlayerView*>(lv_event_get_user_data(e));
    if (!self || self->m_playlist.empty()) return;
    int base = (self->m_currentTrackIndex >= 0) ? self->m_currentTrackIndex : -1;
    int next = (base + 1) % static_cast<int>(self->m_playlist.size());
    self->startTrack(next);
}

void MusicPlayerView::sliderEventCb(lv_event_t* e) {
    MusicPlayerView* self = static_cast<MusicPlayerView*>(lv_event_get_user_data(e));
    if (!self || !self->m_progressSlider) return;

    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSING || code == LV_EVENT_VALUE_CHANGED) {
        if (lv_obj_has_state(self->m_progressSlider, LV_STATE_PRESSED)) {
            self->m_isSeeking = true;
            uint32_t preview = static_cast<uint32_t>(std::max<int32_t>(0, lv_slider_get_value(self->m_progressSlider)));
            self->updateTimeLabels(preview, cbdos::audio::getTotalTimeSec());
        }
    } else if (code == LV_EVENT_RELEASED) {
        self->m_isSeeking = false;
        uint32_t tot = cbdos::audio::getTotalTimeSec();
        if (tot > 0) {
            uint32_t target = static_cast<uint32_t>(std::max<int32_t>(0, lv_slider_get_value(self->m_progressSlider)));
            cbdos::audio::seek(target);
            self->updateTimeLabels(target, tot);
        }
    }
}

void MusicPlayerView::updateTimerCb(lv_timer_t* timer) {
    MusicPlayerView* self = static_cast<MusicPlayerView*>(lv_timer_get_user_data(timer));
    if (!self) return;

    if (cbdos::audio::consumeTrackFinished() && !self->m_playlist.empty()) {
        int base = (self->m_currentTrackIndex >= 0) ? self->m_currentTrackIndex : -1;
        int next = (base + 1) % static_cast<int>(self->m_playlist.size());
        self->startTrack(next);
        return;
    }

    const bool playing = cbdos::audio::isPlaying();
    const bool paused = cbdos::audio::isPaused();

    if (self->m_playBtnLabel) {
        lv_label_set_text(self->m_playBtnLabel, playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    }
    if (self->m_statusLabel) {
        if (playing) {
            lv_label_set_text(self->m_statusLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::PLAYING));
        } else if (paused) {
            lv_label_set_text(self->m_statusLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::PAUSED));
        } else {
            lv_label_set_text(self->m_statusLabel, cbdos::music::lang::tr(cbdos::music::lang::Str::READY));
        }
    }

    if (!self->m_isSeeking && cbdos::audio::hasActiveTrack()) {
        uint32_t cur = cbdos::audio::getCurrentTimeSec();
        uint32_t tot = cbdos::audio::getTotalTimeSec();
        if (self->m_progressSlider && tot > 0) {
            if (tot != self->m_lastSliderTotal) {
                lv_slider_set_range(self->m_progressSlider, 0, static_cast<int32_t>(tot));
                self->m_lastSliderTotal = tot;
            }
            lv_slider_set_value(self->m_progressSlider, static_cast<int32_t>(std::min(cur, tot)), LV_ANIM_OFF);
        }
        self->updateTimeLabels(cur, tot);
    }

    self->updateEqBars(playing);
}

void MusicPlayerView::onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) {
    (void)theme;
    (void)palette;
    if (m_container && lv_obj_is_valid(m_container)) {
        lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    }
}

} // namespace ui
} // namespace cbdos
