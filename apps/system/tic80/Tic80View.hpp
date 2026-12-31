#pragma once

#include "BaseView.hpp"
#include "Tic80Runtime.hpp"
#include <lvgl.h>
#include <cstdint>
#include <string>
#include <vector>

namespace cbdos {
namespace ui {

class Tic80View : public BaseView {
public:
    explicit Tic80View(const std::string& initialPath = "");
    virtual ~Tic80View();

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) override;

private:
    struct PadBtnBinding {
        Tic80View* view;
        uint8_t bit;
    };

    struct BrowserEntry {
        std::string name;
        std::string fullPath;
        bool isDir;
    };

    static void frameTimerCb(lv_timer_t* timer);
    static void padEventCb(lv_event_t* e);
    static void canvasTouchCb(lv_event_t* e);
    static void keyboardEventCb(lv_event_t* e);
    static void btnLoadCb(lv_event_t* e);
    static void btnKbCb(lv_event_t* e);
    static void btnResetCb(lv_event_t* e);
    static void btnStopCb(lv_event_t* e);
    static void modalCloseCb(lv_event_t* e);
    static void modalPinDirCb(lv_event_t* e);
    static void browseUpCb(lv_event_t* e);
    static void browserEntryCb(lv_event_t* e);

    bool startCartridge(const std::string& path);
    void stopCartridge();
    void updateStatusLabel(const std::string& msg);
    void clearCanvas();
    void toggleKeyboard();
    void hideKeyboard();
    void showFilePickerModal();
    void closeFilePickerModal();
    void renderBrowserDir();
    void addPadButton(lv_obj_t* parent, const char* label, uint8_t bit, int x, int y, int w, int h, uint32_t colorHex);
    lv_obj_t* createControlBar(lv_obj_t* parent, int32_t labelW);

    static std::string s_savedDir;

    cbdos::tic80::Tic80Runtime m_runtime;
    std::string m_initialPath;

    lv_obj_t* m_canvas;
    uint16_t* m_canvasBuf;
    int m_scale;
    int m_canvasW;
    int m_canvasH;

    lv_obj_t* m_statusLabel;
    lv_obj_t* m_keyboard;
    lv_obj_t* m_modalMask;
    lv_obj_t* m_modalTitle;
    lv_obj_t* m_modalList;
    lv_timer_t* m_frameTimer;

    uint8_t m_gamepadMask;
    uint8_t m_mouseX;
    uint8_t m_mouseY;
    bool    m_mouseLeft;
    uint8_t m_pendingKey;
    int     m_pendingKeyFrames;

    std::string m_browseDir;
    std::vector<PadBtnBinding*> m_padBindings;
    std::vector<BrowserEntry> m_browserEntries;
};

} // namespace ui
} // namespace cbdos
