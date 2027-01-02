#include "TerminalCommandBar.hpp"
#include "../../themes/DefaultTheme.h"
#include "../UIManager.hpp"
#include <cstring>

namespace cbdos {
namespace ui {

struct QuickKey {
    const char* label;
    const char* bytes;
    size_t len;
};

static const QuickKey s_quickKeys[] = {
    {"ESC", "\x1B", 1},
    {"TAB", "\t", 1},
    {"^C", "\x03", 1},
    {"^D", "\x04", 1},
    {"^L", "\x0C", 1},
    {LV_SYMBOL_UP, "\x1B[A", 3},
    {LV_SYMBOL_DOWN, "\x1B[B", 3},
    {LV_SYMBOL_LEFT, "\x1B[D", 3},
    {LV_SYMBOL_RIGHT, "\x1B[C", 3},
    {"ENTER", "\r", 1},
    {"SPACE", " ", 1}
};

bool TerminalCommandBar::create(lv_obj_t* parent,
                                SendCommandCallback onSendCmd,
                                SendRawCallback onSendRaw,
                                KeyboardVisibilityCallback onKbVisibility) {
    if (!parent) return false;
    m_onSendCmd = onSendCmd;
    m_onSendRaw = onSendRaw;
    m_onKbVisibility = onKbVisibility;

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 0, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_container, 4, 0);
    DefaultTheme::disableScroll(m_container);

    // Fila 1: Protocolo + Botones Rápidos (Scroll horizontal para teclas tácticas)
    lv_obj_t* quickRow = lv_obj_create(m_container);
    lv_obj_set_size(quickRow, LV_PCT(100), 34);
    lv_obj_set_style_bg_opa(quickRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(quickRow, 0, 0);
    lv_obj_set_style_pad_all(quickRow, 0, 0);
    lv_obj_set_flex_flow(quickRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(quickRow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(quickRow, 4, 0);
    lv_obj_set_scroll_dir(quickRow, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(quickRow, LV_SCROLLBAR_MODE_OFF);

    m_ddLineEnding = lv_dropdown_create(quickRow);
    lv_dropdown_set_options(m_ddLineEnding, "CRLF\nLF\nCR\nNone");
    lv_dropdown_set_selected(m_ddLineEnding, 0);
    lv_obj_set_width(m_ddLineEnding, 74);
    lv_obj_set_style_text_font(m_ddLineEnding, &lv_font_montserrat_12, 0);
    lv_obj_add_event_cb(m_ddLineEnding, lineEndingChangedCb, LV_EVENT_VALUE_CHANGED, this);

    m_btnEcho = lv_button_create(quickRow);
    DefaultTheme::applyButton(m_btnEcho, 6);
    lv_obj_set_size(m_btnEcho, 70, 28);
    lv_obj_set_style_bg_color(m_btnEcho, lv_palette_main(LV_PALETTE_GREY), 0);
    m_lblEcho = lv_label_create(m_btnEcho);
    lv_label_set_text(m_lblEcho, "Echo: OFF");
    lv_obj_set_style_text_font(m_lblEcho, &lv_font_montserrat_12, 0);
    lv_obj_center(m_lblEcho);
    lv_obj_add_event_cb(m_btnEcho, echoToggleBtnCb, LV_EVENT_CLICKED, this);

    m_btnRaw = lv_button_create(quickRow);
    DefaultTheme::applyButton(m_btnRaw, 6);
    lv_obj_set_size(m_btnRaw, 68, 28);
    lv_obj_set_style_bg_color(m_btnRaw, lv_palette_main(LV_PALETTE_GREY), 0);
    m_lblRaw = lv_label_create(m_btnRaw);
    lv_label_set_text(m_lblRaw, "Raw: OFF");
    lv_obj_set_style_text_font(m_lblRaw, &lv_font_montserrat_12, 0);
    lv_obj_center(m_lblRaw);
    lv_obj_add_event_cb(m_btnRaw, rawToggleBtnCb, LV_EVENT_CLICKED, this);

    for (const auto& qk : s_quickKeys) {
        lv_obj_t* btn = lv_button_create(quickRow);
        DefaultTheme::applyButton(btn, 6);
        lv_obj_set_size(btn, 48, 28);
        lv_obj_t* lbl = lv_label_create(btn);
        lv_label_set_text(lbl, qk.label);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
        lv_obj_center(lbl);
        lv_obj_set_user_data(btn, (void*)&qk);
        lv_obj_add_event_cb(btn, quickKeyBtnCb, LV_EVENT_CLICKED, this);
    }

    // Fila 2: Input + Botón Enviar + Botón Teclado
    lv_obj_t* inputRow = lv_obj_create(m_container);
    lv_obj_set_size(inputRow, LV_PCT(100), 38);
    lv_obj_set_style_bg_opa(inputRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(inputRow, 0, 0);
    lv_obj_set_style_pad_all(inputRow, 0, 0);
    lv_obj_set_flex_flow(inputRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(inputRow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(inputRow, 4, 0);
    DefaultTheme::disableScroll(inputRow);

    m_inputCmd = lv_textarea_create(inputRow);
    lv_obj_set_flex_grow(m_inputCmd, 1);
    lv_obj_set_height(m_inputCmd, 36);
    DefaultTheme::applyTextArea(m_inputCmd, 8);
    lv_textarea_set_one_line(m_inputCmd, true);
    lv_textarea_set_placeholder_text(m_inputCmd, "Comando...");
    lv_obj_set_style_text_font(m_inputCmd, &lv_font_montserrat_12, 0);
    lv_obj_add_event_cb(m_inputCmd, inputChangedCb, LV_EVENT_VALUE_CHANGED, this);
    lv_obj_add_event_cb(m_inputCmd, inputReadyCb, LV_EVENT_READY, this);

    m_btnSend = lv_button_create(inputRow);
    DefaultTheme::applyButton(m_btnSend, 8);
    lv_obj_set_size(m_btnSend, 50, 36);
    lv_obj_t* lblSend = lv_label_create(m_btnSend);
    lv_label_set_text(lblSend, LV_SYMBOL_PLAY);
    lv_obj_center(lblSend);
    lv_obj_add_event_cb(m_btnSend, sendBtnCb, LV_EVENT_CLICKED, this);

    m_btnToggleKb = lv_button_create(inputRow);
    DefaultTheme::applyButton(m_btnToggleKb, 8);
    lv_obj_set_size(m_btnToggleKb, 42, 36);
    lv_obj_t* lblKb = lv_label_create(m_btnToggleKb);
    lv_label_set_text(lblKb, LV_SYMBOL_KEYBOARD);
    lv_obj_center(lblKb);
    lv_obj_add_event_cb(m_btnToggleKb, kbToggleBtnCb, LV_EVENT_CLICKED, this);

    // Teclado Virtual (permanece abierto para sesiones interactivas)
    UIManager::attachKeyboard(m_inputCmd, {
        .autoCloseOnSubmit = false,
        .onSubmit = [this](const char*) {
            this->executeCommand();
        },
        .onVisibilityChanged = [this](bool visible, int32_t height) {
            if (m_onKbVisibility) m_onKbVisibility(visible, height);
        }
    });

    return true;
}

void TerminalCommandBar::setRawMode(bool enabled) {
    m_rawMode = enabled;
    if (m_btnRaw && m_lblRaw) {
        lv_obj_set_style_bg_color(m_btnRaw,
            enabled ? lv_palette_main(LV_PALETTE_GREEN) : lv_palette_main(LV_PALETTE_GREY), 0);
        lv_label_set_text(m_lblRaw, enabled ? "Raw: ON" : "Raw: OFF");
    }
    if (m_inputCmd) {
        m_suppressValueChange = true;
        if (enabled) {
            lv_textarea_set_placeholder_text(m_inputCmd, "Raw (tecla a tecla)...");
            lv_textarea_set_text(m_inputCmd, " ");
            m_rawPrevText = " ";
        } else {
            lv_textarea_set_placeholder_text(m_inputCmd, "Comando...");
            lv_textarea_set_text(m_inputCmd, "");
            m_rawPrevText.clear();
        }
        m_suppressValueChange = false;
    }
}

void TerminalCommandBar::executeCommand() {
    if (!m_inputCmd) return;
    if (m_rawMode) {
        if (m_onSendRaw) {
            m_onSendRaw("\r", 1);
        }
        m_suppressValueChange = true;
        lv_textarea_set_text(m_inputCmd, " ");
        m_rawPrevText = " ";
        m_suppressValueChange = false;
        return;
    }
    const char* txt = lv_textarea_get_text(m_inputCmd);
    if (txt && strlen(txt) > 0 && m_onSendCmd) {
        m_onSendCmd(txt, m_lineEnding, m_localEcho);
        m_suppressValueChange = true;
        lv_textarea_set_text(m_inputCmd, "");
        m_suppressValueChange = false;
    }
}

void TerminalCommandBar::lineEndingChangedCb(lv_event_t* e) {
    auto* self = static_cast<TerminalCommandBar*>(lv_event_get_user_data(e));
    if (!self || !self->m_ddLineEnding) return;
    uint32_t sel = lv_dropdown_get_selected(self->m_ddLineEnding);
    switch (sel) {
        case 0: self->m_lineEnding = cbdos::serial::LineEnding::CRLF; break;
        case 1: self->m_lineEnding = cbdos::serial::LineEnding::LF;   break;
        case 2: self->m_lineEnding = cbdos::serial::LineEnding::CR;   break;
        case 3: self->m_lineEnding = cbdos::serial::LineEnding::NONE; break;
        default: self->m_lineEnding = cbdos::serial::LineEnding::CRLF; break;
    }
}

void TerminalCommandBar::echoToggleBtnCb(lv_event_t* e) {
    auto* self = static_cast<TerminalCommandBar*>(lv_event_get_user_data(e));
    if (!self || !self->m_btnEcho || !self->m_lblEcho) return;
    self->m_localEcho = !self->m_localEcho;
    if (self->m_localEcho) {
        lv_obj_set_style_bg_color(self->m_btnEcho, lv_palette_main(LV_PALETTE_BLUE), 0);
        lv_label_set_text(self->m_lblEcho, "Echo: ON");
    } else {
        lv_obj_set_style_bg_color(self->m_btnEcho, lv_palette_main(LV_PALETTE_GREY), 0);
        lv_label_set_text(self->m_lblEcho, "Echo: OFF");
    }
}

void TerminalCommandBar::rawToggleBtnCb(lv_event_t* e) {
    auto* self = static_cast<TerminalCommandBar*>(lv_event_get_user_data(e));
    if (!self) return;
    self->setRawMode(!self->m_rawMode);
}

void TerminalCommandBar::inputChangedCb(lv_event_t* e) {
    auto* self = static_cast<TerminalCommandBar*>(lv_event_get_user_data(e));
    if (!self || !self->m_rawMode || self->m_suppressValueChange || !self->m_inputCmd) return;

    const char* txt = lv_textarea_get_text(self->m_inputCmd);
    std::string cur = txt ? txt : "";
    const std::string& prev = self->m_rawPrevText;

    if (cur.size() > prev.size() && cur.rfind(prev, 0) == 0) {
        std::string added = cur.substr(prev.size());
        if (self->m_onSendRaw && !added.empty()) {
            self->m_onSendRaw(added.data(), added.size());
        }
    } else if (cur.size() < prev.size()) {
        size_t deleted = prev.size() - cur.size();
        if (self->m_onSendRaw) {
            for (size_t i = 0; i < deleted; ++i) {
                self->m_onSendRaw("\x7f", 1);
            }
        }
    }

    // Mantener el centinela " " para detectar backspace incluso con linea vacia
    self->m_suppressValueChange = true;
    lv_textarea_set_text(self->m_inputCmd, " ");
    self->m_rawPrevText = " ";
    self->m_suppressValueChange = false;
}

void TerminalCommandBar::inputReadyCb(lv_event_t* e) {
    auto* self = static_cast<TerminalCommandBar*>(lv_event_get_user_data(e));
    if (!self) return;
    // Evitar doble envío cuando el teclado virtual ya llama onSubmit desde kb_event_cb
    if (UIManager::getActiveKeyboard() == nullptr) {
        self->executeCommand();
    }
}

void TerminalCommandBar::sendBtnCb(lv_event_t* e) {
    auto* self = static_cast<TerminalCommandBar*>(lv_event_get_user_data(e));
    if (self) self->executeCommand();
}

void TerminalCommandBar::kbToggleBtnCb(lv_event_t* e) {
    auto* self = static_cast<TerminalCommandBar*>(lv_event_get_user_data(e));
    if (!self || !self->m_inputCmd) return;
    if (UIManager::getActiveKeyboard() != nullptr) {
        UIManager::closeKeyboard();
    } else {
        UIManager::openKeyboard(self->m_inputCmd, true);
    }
}

void TerminalCommandBar::quickKeyBtnCb(lv_event_t* e) {
    auto* self = static_cast<TerminalCommandBar*>(lv_event_get_user_data(e));
    auto* target = (lv_obj_t*)lv_event_get_current_target(e);
    if (!self || !target) return;
    const auto* qk = static_cast<const QuickKey*>(lv_obj_get_user_data(target));
    if (self->m_onSendRaw && qk) {
        self->m_onSendRaw(qk->bytes, qk->len);
    }
}

} // namespace ui
} // namespace cbdos
