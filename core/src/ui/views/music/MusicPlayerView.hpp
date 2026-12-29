#pragma once

#include "BaseView.hpp"
#include "cbdos/audio.hpp"
#include <vector>
#include <string>
#include <cstdint>

namespace cbdos {
namespace ui {

struct TrackItem {
    std::string name;
    std::string path;
};

class MusicPlayerView : public BaseView {
public:
    MusicPlayerView();
    virtual ~MusicPlayerView() = default;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) override;

private:
    void scanAudioFilesSD();
    void renderPlaylist(lv_obj_t* parent);
    void startTrack(int index);
    void syncFromAudioEngine();
    void applyTrackMetadata(const cbdos::audio::TrackMetadata& meta, const std::string& fallbackTitle);
    void highlightActiveTrack(int activeIndex, bool scrollToActive);
    void updateTimeLabels(uint32_t curSec, uint32_t totalSec);
    void updateEqBars(bool isPlaying);

    static void updateTimerCb(lv_timer_t* timer);
    static void trackClickCb(lv_event_t* e);
    static void playPauseCb(lv_event_t* e);
    static void prevTrackCb(lv_event_t* e);
    static void nextTrackCb(lv_event_t* e);
    static void sliderEventCb(lv_event_t* e);

    lv_obj_t* m_playerCard = nullptr;
    lv_obj_t* m_listContainer = nullptr;

    lv_obj_t* m_coverBox = nullptr;
    lv_obj_t* m_coverImg = nullptr;
    lv_obj_t* m_placeholderBox = nullptr;
    lv_obj_t* m_eqBars[4] = {nullptr, nullptr, nullptr, nullptr};
    int32_t m_coverSize = 76;
    bool m_hasCover = false;
    uint32_t m_eqPhase = 0;

    lv_obj_t* m_titleLabel = nullptr;
    lv_obj_t* m_artistLabel = nullptr;
    lv_obj_t* m_statusLabel = nullptr;
    lv_obj_t* m_progressSlider = nullptr;
    lv_obj_t* m_timeCurLabel = nullptr;
    lv_obj_t* m_timeTotalLabel = nullptr;
    lv_obj_t* m_playBtn = nullptr;
    lv_obj_t* m_playBtnLabel = nullptr;

    lv_timer_t* m_updateTimer = nullptr;

    std::vector<TrackItem> m_playlist;
    std::vector<lv_obj_t*> m_trackButtons;
    int m_currentTrackIndex = -1;
    bool m_isSeeking = false;
    uint32_t m_lastSliderTotal = 0;
};

} // namespace ui
} // namespace cbdos
