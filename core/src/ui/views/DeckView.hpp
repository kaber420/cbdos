#pragma once
#include "BaseView.hpp"
#include <cstddef>
#include <lvgl.h>

namespace cbdos {
namespace ui {

class DeckView : public BaseView {
public:
    DeckView();
    ~DeckView() override = default;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;
    void onShow() override;
    void onHide() override;
    void onThemeChanged(cbdos::theme::ThemeType theme,
                        const cbdos::theme::ThemePalette& palette) override;

private:
    void buildStatusBar(lv_obj_t* parent);
    void buildProfileBar(lv_obj_t* parent);
    void buildGrid(lv_obj_t* parent);
    void rebuildGrid();
    void updateProfileStyles();
    void refreshStatus();

    static void openUsbModalCb(lv_event_t* e);
    static void profileBtnCb(lv_event_t* e);
    static void deckBtnCb(lv_event_t* e);
    static void statusTimerCb(lv_timer_t* t);

    lv_obj_t* m_statusLabel = nullptr;
    lv_obj_t* m_modeBtn = nullptr;
    lv_obj_t* m_profileRow = nullptr;
    lv_obj_t* m_grid = nullptr;
    lv_timer_t* m_timer = nullptr;
    size_t m_activeProfile = 0;
};

}  // namespace ui
}  // namespace cbdos
