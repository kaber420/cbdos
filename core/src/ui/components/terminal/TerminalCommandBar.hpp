#pragma once
#include <lvgl.h>
#include <string>
#include <functional>
#include "cbdos/serial.hpp"

namespace cbdos {
namespace ui {

class TerminalCommandBar {
public:
    using SendCommandCallback = std::function<void(const std::string& cmd, cbdos::serial::LineEnding ending, bool localEcho)>;
    using SendRawCallback = std::function<void(const char* bytes, size_t len)>;
    using KeyboardVisibilityCallback = std::function<void(bool visible, int32_t height)>;

    TerminalCommandBar() = default;
    ~TerminalCommandBar() = default;

    bool create(lv_obj_t* parent,
                SendCommandCallback onSendCmd,
                SendRawCallback onSendRaw,
                KeyboardVisibilityCallback onKbVisibility = nullptr);
    void executeCommand();
    void setRawMode(bool enabled);
    bool isRawMode() const { return m_rawMode; }
    cbdos::serial::LineEnding getLineEnding() const { return m_lineEnding; }
    bool isLocalEcho() const { return m_localEcho; }

private:
    static void lineEndingChangedCb(lv_event_t* e);
    static void echoToggleBtnCb(lv_event_t* e);
    static void rawToggleBtnCb(lv_event_t* e);
    static void inputChangedCb(lv_event_t* e);
    static void inputReadyCb(lv_event_t* e);
    static void sendBtnCb(lv_event_t* e);
    static void kbToggleBtnCb(lv_event_t* e);
    static void quickKeyBtnCb(lv_event_t* e);

    lv_obj_t* m_container = nullptr;
    lv_obj_t* m_ddLineEnding = nullptr;
    lv_obj_t* m_btnEcho = nullptr;
    lv_obj_t* m_lblEcho = nullptr;
    lv_obj_t* m_btnRaw = nullptr;
    lv_obj_t* m_lblRaw = nullptr;
    lv_obj_t* m_inputCmd = nullptr;
    lv_obj_t* m_btnSend = nullptr;
    lv_obj_t* m_btnToggleKb = nullptr;

    bool m_localEcho = false;
    bool m_rawMode = false;
    bool m_suppressValueChange = false;
    std::string m_rawPrevText;
    cbdos::serial::LineEnding m_lineEnding = cbdos::serial::LineEnding::CRLF;

    SendCommandCallback m_onSendCmd;
    SendRawCallback m_onSendRaw;
    KeyboardVisibilityCallback m_onKbVisibility;
};

} // namespace ui
} // namespace cbdos
