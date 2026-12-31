#include "Tic80View.hpp"
#include "themes/DefaultTheme.h"
#include "cbdos/memory.hpp"
#include "cbdos/storage.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace cbdos {
namespace ui {

using namespace cbdos::tic80;

std::string Tic80View::s_savedDir = "/sdcard";

Tic80View::Tic80View(const std::string& initialPath)
    : BaseView("TIC-80 Lite"),
      m_initialPath(initialPath),
      m_canvas(nullptr),
      m_canvasBuf(nullptr),
      m_scale(1),
      m_canvasW(Tic80Runtime::SCREEN_W),
      m_canvasH(Tic80Runtime::SCREEN_H),
      m_statusLabel(nullptr),
      m_keyboard(nullptr),
      m_modalMask(nullptr),
      m_modalTitle(nullptr),
      m_modalList(nullptr),
      m_frameTimer(nullptr),
      m_gamepadMask(0),
      m_mouseX(0),
      m_mouseY(0),
      m_mouseLeft(false),
      m_pendingKey(0),
      m_pendingKeyFrames(0),
      m_browseDir(s_savedDir) {
}

Tic80View::~Tic80View() {
    onDestroy();
}

void Tic80View::addPadButton(lv_obj_t* parent, const char* label, uint8_t bit,
                             int x, int y, int w, int h, uint32_t colorHex) {
    lv_obj_t* btn = lv_button_create(parent);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_style_radius(btn, 10, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(colorHex), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(btn, 2, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(0x475569), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x38BDF8), LV_STATE_PRESSED);

    lv_obj_t* lbl = lv_label_create(btn);
    lv_label_set_text(lbl, label);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
    lv_obj_center(lbl);

    auto* binding = new PadBtnBinding{this, bit};
    m_padBindings.push_back(binding);

    lv_obj_add_event_cb(btn, padEventCb, LV_EVENT_PRESSED, binding);
    lv_obj_add_event_cb(btn, padEventCb, LV_EVENT_RELEASED, binding);
    lv_obj_add_event_cb(btn, padEventCb, LV_EVENT_PRESS_LOST, binding);
}

lv_obj_t* Tic80View::createControlBar(lv_obj_t* parent, int32_t labelW) {
    lv_obj_t* ctrlBar = lv_obj_create(parent);
    lv_obj_set_size(ctrlBar, LV_PCT(100), 44);
    lv_obj_set_style_bg_color(ctrlBar, lv_color_hex(0x111827), 0);
    lv_obj_set_style_border_width(ctrlBar, 0, 0);
    lv_obj_set_style_pad_hor(ctrlBar, 8, 0);
    lv_obj_set_style_pad_ver(ctrlBar, 4, 0);
    lv_obj_set_flex_flow(ctrlBar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ctrlBar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(ctrlBar);

    m_statusLabel = lv_label_create(ctrlBar);
    lv_label_set_text(m_statusLabel, "Sin cartucho");
    lv_label_set_long_mode(m_statusLabel, LV_LABEL_LONG_DOT);
    lv_obj_set_width(m_statusLabel, labelW);
    lv_obj_set_style_text_color(m_statusLabel, lv_color_hex(0x94A3B8), 0);
    lv_obj_set_style_text_font(m_statusLabel, &lv_font_montserrat_12, 0);

    lv_obj_t* btnRow = lv_obj_create(ctrlBar);
    lv_obj_set_size(btnRow, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(btnRow, 0, 0);
    lv_obj_set_style_border_width(btnRow, 0, 0);
    lv_obj_set_style_pad_all(btnRow, 0, 0);
    lv_obj_set_style_pad_column(btnRow, 6, 0);
    lv_obj_set_flex_flow(btnRow, LV_FLEX_FLOW_ROW);
    DefaultTheme::disableScroll(btnRow);

    auto makeSmallBtn = [](lv_obj_t* p, const char* txt, lv_event_cb_t cb, void* ud, uint32_t bg) {
        lv_obj_t* b = lv_button_create(p);
        lv_obj_set_size(b, LV_SIZE_CONTENT, 32);
        lv_obj_set_style_pad_hor(b, 10, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
        lv_obj_set_style_radius(b, 6, 0);
        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, txt);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
        lv_obj_center(l);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
        return b;
    };

    makeSmallBtn(btnRow, "Cargar .tic", btnLoadCb, this, 0x2563EB);
    makeSmallBtn(btnRow, "KB", btnKbCb, this, 0x0F766E);
    makeSmallBtn(btnRow, "Reset", btnResetCb, this, 0x334155);
    makeSmallBtn(btnRow, "Stop", btnStopCb, this, 0xB91C1C);

    return ctrlBar;
}

bool Tic80View::onCreate(lv_obj_t* parent) {
    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(m_container, lv_color_hex(0x0B1120), 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 0, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(m_container, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(m_container);

    const int32_t dispW = lv_display_get_horizontal_resolution(nullptr);
    const int32_t dispH = lv_display_get_vertical_resolution(nullptr);
    const bool isLandscape = (dispW > dispH);

    // Escala exacta según resolución horizontal (2x = 480x272 en P4/JC1060, 1x = 240x136 en S3)
    m_scale = (dispW >= Tic80Runtime::SCREEN_W * 2) ? 2 : 1;
    m_canvasW = Tic80Runtime::SCREEN_W * m_scale;
    m_canvasH = Tic80Runtime::SCREEN_H * m_scale;

    const size_t bufBytes = static_cast<size_t>(m_canvasW) * static_cast<size_t>(m_canvasH) * sizeof(uint16_t);
    m_canvasBuf = static_cast<uint16_t*>(cbdos::mem::alloc_psram(bufBytes));
    if (!m_canvasBuf) {
        m_canvasBuf = static_cast<uint16_t*>(std::malloc(bufBytes));
    }

    auto setupCanvas = [&](lv_obj_t* host) {
        m_canvas = lv_canvas_create(host);
        lv_obj_set_size(m_canvas, m_canvasW, m_canvasH);
        lv_obj_set_style_bg_color(m_canvas, lv_color_hex(0x000000), 0);
        lv_obj_set_style_border_width(m_canvas, 1, 0);
        lv_obj_set_style_border_color(m_canvas, lv_color_hex(0x1E293B), 0);
        if (m_canvasBuf) {
            std::memset(m_canvasBuf, 0, bufBytes);
            lv_canvas_set_buffer(m_canvas, m_canvasBuf, m_canvasW, m_canvasH, LV_COLOR_FORMAT_RGB565);
        }
        // Tocar la pantalla del juego -> mouse() de TIC-80
        lv_obj_add_flag(m_canvas, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(m_canvas, canvasTouchCb, LV_EVENT_PRESSED, this);
        lv_obj_add_event_cb(m_canvas, canvasTouchCb, LV_EVENT_PRESSING, this);
        lv_obj_add_event_cb(m_canvas, canvasTouchCb, LV_EVENT_RELEASED, this);
        lv_obj_add_event_cb(m_canvas, canvasTouchCb, LV_EVENT_PRESS_LOST, this);
    };

    if (isLandscape) {
        createControlBar(m_container, 240);

        lv_obj_t* row = lv_obj_create(m_container);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_flex_grow(row, 1);
        lv_obj_set_style_bg_color(row, lv_color_hex(0x0F172A), 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 6, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        DefaultTheme::disableScroll(row);

        // Panel D-Pad izquierdo
        lv_obj_t* dpadBox = lv_obj_create(row);
        lv_obj_set_size(dpadBox, 196, 220);
        lv_obj_set_style_bg_opa(dpadBox, 0, 0);
        lv_obj_set_style_border_width(dpadBox, 0, 0);
        lv_obj_set_style_pad_all(dpadBox, 0, 0);
        DefaultTheme::disableScroll(dpadBox);

        const int sz = 58, gap = 4, dx = 7, dy = 18;
        addPadButton(dpadBox, LV_SYMBOL_UP,    BTN_UP,    dx + sz + gap, dy,            sz, sz, 0x1E293B);
        addPadButton(dpadBox, LV_SYMBOL_DOWN,  BTN_DOWN,  dx + sz + gap, dy + (sz+gap)*2, sz, sz, 0x1E293B);
        addPadButton(dpadBox, LV_SYMBOL_LEFT,  BTN_LEFT,  dx,            dy + sz + gap, sz, sz, 0x1E293B);
        addPadButton(dpadBox, LV_SYMBOL_RIGHT, BTN_RIGHT, dx + (sz+gap)*2, dy + sz + gap, sz, sz, 0x1E293B);

        setupCanvas(row);

        // Panel botones de acción derecho
        lv_obj_t* actBox = lv_obj_create(row);
        lv_obj_set_size(actBox, 196, 220);
        lv_obj_set_style_bg_opa(actBox, 0, 0);
        lv_obj_set_style_border_width(actBox, 0, 0);
        lv_obj_set_style_pad_all(actBox, 0, 0);
        DefaultTheme::disableScroll(actBox);

        addPadButton(actBox, "Y", BTN_Y, dx + sz + gap, dy,            sz, sz, 0xCA8A04);
        addPadButton(actBox, "X", BTN_X, dx,            dy + sz + gap, sz, sz, 0x2563EB);
        addPadButton(actBox, "A", BTN_A, dx + (sz+gap)*2, dy + sz + gap, sz, sz, 0x16A34A);
        addPadButton(actBox, "B", BTN_B, dx + sz + gap, dy + (sz+gap)*2, sz, sz, 0xDC2626);
    } else {
        setupCanvas(m_container);
        createControlBar(m_container, dispW >= 480 ? 150 : 80);

        lv_obj_t* padArea = lv_obj_create(m_container);
        lv_obj_set_width(padArea, LV_PCT(100));
        lv_obj_set_flex_grow(padArea, 1);
        lv_obj_set_style_bg_color(padArea, lv_color_hex(0x0F172A), 0);
        lv_obj_set_style_border_width(padArea, 0, 0);
        lv_obj_set_style_pad_all(padArea, 0, 0);
        DefaultTheme::disableScroll(padArea);

        if (dispW >= 480) {
            const int dpadX = 36, dpadY = 80, sz = 62, gap = 4;
            addPadButton(padArea, LV_SYMBOL_UP,    BTN_UP,    dpadX + sz + gap, dpadY,            sz, sz, 0x1E293B);
            addPadButton(padArea, LV_SYMBOL_DOWN,  BTN_DOWN,  dpadX + sz + gap, dpadY + (sz+gap)*2, sz, sz, 0x1E293B);
            addPadButton(padArea, LV_SYMBOL_LEFT,  BTN_LEFT,  dpadX,            dpadY + sz + gap, sz, sz, 0x1E293B);
            addPadButton(padArea, LV_SYMBOL_RIGHT, BTN_RIGHT, dpadX + (sz+gap)*2, dpadY + sz + gap, sz, sz, 0x1E293B);

            const int actX = 278, actY = 92;
            addPadButton(padArea, "Y", BTN_Y, actX + sz + 8,   actY,          sz, sz, 0xCA8A04);
            addPadButton(padArea, "X", BTN_X, actX,            actY + sz + 8, sz, sz, 0x2563EB);
            addPadButton(padArea, "A", BTN_A, actX + (sz+8)*2, actY + sz + 8, sz, sz, 0x16A34A);
            addPadButton(padArea, "B", BTN_B, actX + sz + 8,   actY + (sz+8)*2, sz, sz, 0xDC2626);
        } else {
            const int dpadX = 16, dpadY = 44, sz = 44, gap = 2;
            addPadButton(padArea, LV_SYMBOL_UP,    BTN_UP,    dpadX + sz + gap, dpadY,            sz, sz, 0x1E293B);
            addPadButton(padArea, LV_SYMBOL_DOWN,  BTN_DOWN,  dpadX + sz + gap, dpadY + (sz+gap)*2, sz, sz, 0x1E293B);
            addPadButton(padArea, LV_SYMBOL_LEFT,  BTN_LEFT,  dpadX,            dpadY + sz + gap, sz, sz, 0x1E293B);
            addPadButton(padArea, LV_SYMBOL_RIGHT, BTN_RIGHT, dpadX + (sz+gap)*2, dpadY + sz + gap, sz, sz, 0x1E293B);

            const int actX = 172, actY = 44;
            addPadButton(padArea, "Y", BTN_Y, actX + sz + 4,   actY,          sz, sz, 0xCA8A04);
            addPadButton(padArea, "X", BTN_X, actX,            actY + sz + 4, sz, sz, 0x2563EB);
            addPadButton(padArea, "A", BTN_A, actX + (sz+4)*2, actY + sz + 4, sz, sz, 0x16A34A);
            addPadButton(padArea, "B", BTN_B, actX + sz + 4,   actY + (sz+4)*2, sz, sz, 0xDC2626);
        }
    }

    if (!m_initialPath.empty()) {
        startCartridge(m_initialPath);
    }

    return true;
}

void Tic80View::onDestroy() {
    hideKeyboard();
    closeFilePickerModal();
    stopCartridge();

    for (auto* b : m_padBindings) {
        delete b;
    }
    m_padBindings.clear();

    if (m_canvasBuf) {
        cbdos::mem::free_mem(m_canvasBuf);
        m_canvasBuf = nullptr;
    }
    m_canvas = nullptr;
    m_statusLabel = nullptr;
    m_container = nullptr;
}

void Tic80View::onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) {
    (void)theme;
    (void)palette;
}

void Tic80View::updateStatusLabel(const std::string& msg) {
    if (m_statusLabel && lv_obj_is_valid(m_statusLabel)) {
        lv_label_set_text(m_statusLabel, msg.c_str());
    }
}

void Tic80View::clearCanvas() {
    if (m_canvasBuf) {
        std::memset(m_canvasBuf, 0, static_cast<size_t>(m_canvasW) * static_cast<size_t>(m_canvasH) * sizeof(uint16_t));
    }
    if (m_canvas && lv_obj_is_valid(m_canvas)) {
        lv_obj_invalidate(m_canvas);
    }
}

bool Tic80View::startCartridge(const std::string& path) {
    stopCartridge();
    m_gamepadMask = 0;
    m_mouseLeft = false;
    m_pendingKey = 0;
    m_pendingKeyFrames = 0;

    // Save parent folder so the picker remembers where user keeps games.
    size_t slash = path.find_last_of('/');
    if (slash != std::string::npos && slash > 0) {
        s_savedDir = path.substr(0, slash);
        m_browseDir = s_savedDir;
    }

    if (!m_runtime.loadCartridge(path)) {
        updateStatusLabel(m_runtime.getLastError().empty() ? "Error al cargar" : m_runtime.getLastError());
        clearCanvas();
        return false;
    }

    updateStatusLabel(m_runtime.getCartName());
    m_frameTimer = lv_timer_create(frameTimerCb, 16, this);
    return true;
}

void Tic80View::stopCartridge() {
    if (m_frameTimer) {
        lv_timer_delete(m_frameTimer);
        m_frameTimer = nullptr;
    }
    m_gamepadMask = 0;
    m_mouseLeft = false;
    m_pendingKey = 0;
    m_pendingKeyFrames = 0;
    m_runtime.unload();
    clearCanvas();
    updateStatusLabel("Sin cartucho");
}

void Tic80View::frameTimerCb(lv_timer_t* timer) {
    auto* self = static_cast<Tic80View*>(lv_timer_get_user_data(timer));
    if (!self || !self->m_runtime.isLoaded()) return;

    Tic80Input in{};
    in.gamepad = self->m_gamepadMask;
    in.mouseX = self->m_mouseX;
    in.mouseY = self->m_mouseY;
    in.mouseLeft = self->m_mouseLeft;
    if (self->m_pendingKeyFrames > 0) {
        in.keyCode = self->m_pendingKey;
        --self->m_pendingKeyFrames;
        if (self->m_pendingKeyFrames == 0) {
            self->m_pendingKey = 0;
        }
    }

    bool ok = self->m_runtime.tick(
        in,
        self->m_canvasBuf,
        self->m_canvasW,
        self->m_canvasH,
        self->m_scale
    );

    if (!ok) {
        std::string err = self->m_runtime.exitRequested()
            ? "Juego finalizado"
            : (self->m_runtime.getLastError().empty() ? "Error de ejecucion" : self->m_runtime.getLastError());
        self->stopCartridge();
        self->updateStatusLabel(err);
        return;
    }

    if (self->m_canvas && lv_obj_is_valid(self->m_canvas)) {
        lv_obj_invalidate(self->m_canvas);
    }
}

void Tic80View::padEventCb(lv_event_t* e) {
    auto* b = static_cast<PadBtnBinding*>(lv_event_get_user_data(e));
    if (!b || !b->view) return;
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        b->view->m_gamepadMask |= b->bit;
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        b->view->m_gamepadMask &= static_cast<uint8_t>(~b->bit);
    }
}

void Tic80View::canvasTouchCb(lv_event_t* e) {
    auto* self = static_cast<Tic80View*>(lv_event_get_user_data(e));
    if (!self || !self->m_canvas) return;
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING) {
        lv_indev_t* indev = lv_indev_active();
        if (!indev) return;
        lv_point_t pt{};
        lv_indev_get_point(indev, &pt);
        lv_area_t area{};
        lv_obj_get_coords(self->m_canvas, &area);

        int lx = (pt.x - area.x1) / self->m_scale;
        int ly = (pt.y - area.y1) / self->m_scale;
        lx = std::clamp(lx, 0, Tic80Runtime::SCREEN_W - 1);
        ly = std::clamp(ly, 0, Tic80Runtime::SCREEN_H - 1);

        self->m_mouseX = static_cast<uint8_t>(lx);
        self->m_mouseY = static_cast<uint8_t>(ly);
        self->m_mouseLeft = true;
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        self->m_mouseLeft = false;
    }
}

void Tic80View::hideKeyboard() {
    if (m_keyboard && lv_obj_is_valid(m_keyboard)) {
        lv_obj_delete(m_keyboard);
    }
    m_keyboard = nullptr;
}

void Tic80View::toggleKeyboard() {
    if (m_keyboard && lv_obj_is_valid(m_keyboard)) {
        hideKeyboard();
        return;
    }
    if (!m_container || !lv_obj_is_valid(m_container)) return;

    m_keyboard = lv_keyboard_create(m_container);
    lv_obj_add_flag(m_keyboard, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_size(m_keyboard, LV_PCT(100), LV_PCT(46));
    lv_obj_align(m_keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_move_foreground(m_keyboard);
    lv_obj_add_event_cb(m_keyboard, keyboardEventCb, LV_EVENT_VALUE_CHANGED, this);
}

void Tic80View::keyboardEventCb(lv_event_t* e) {
    auto* self = static_cast<Tic80View*>(lv_event_get_user_data(e));
    if (!self || !self->m_keyboard) return;

    uint32_t btnId = lv_buttonmatrix_get_selected_button(self->m_keyboard);
    const char* txt = lv_buttonmatrix_get_button_text(self->m_keyboard, btnId);
    if (!txt || !txt[0]) return;

    if (std::strcmp(txt, LV_SYMBOL_KEYBOARD) == 0 || std::strcmp(txt, LV_SYMBOL_CLOSE) == 0) {
        self->hideKeyboard();
        return;
    }

    uint8_t keyCode = 0;
    if (std::strcmp(txt, LV_SYMBOL_BACKSPACE) == 0) {
        keyCode = Tic80Runtime::charToTicKey('\b');
    } else if (std::strcmp(txt, LV_SYMBOL_NEW_LINE) == 0 ||
               std::strcmp(txt, LV_SYMBOL_OK) == 0 ||
               std::strcmp(txt, "Enter") == 0) {
        keyCode = Tic80Runtime::charToTicKey('\n');
    } else if (txt[1] == '\0') {
        keyCode = Tic80Runtime::charToTicKey(txt[0]);
    }

    if (keyCode != 0) {
        self->m_pendingKey = keyCode;
        self->m_pendingKeyFrames = 2;
    }
}

void Tic80View::btnLoadCb(lv_event_t* e) {
    auto* self = static_cast<Tic80View*>(lv_event_get_user_data(e));
    if (self) self->showFilePickerModal();
}

void Tic80View::btnKbCb(lv_event_t* e) {
    auto* self = static_cast<Tic80View*>(lv_event_get_user_data(e));
    if (self) self->toggleKeyboard();
}

void Tic80View::btnResetCb(lv_event_t* e) {
    auto* self = static_cast<Tic80View*>(lv_event_get_user_data(e));
    if (self && self->m_runtime.isLoaded()) {
        self->m_runtime.reset();
    }
}

void Tic80View::btnStopCb(lv_event_t* e) {
    auto* self = static_cast<Tic80View*>(lv_event_get_user_data(e));
    if (self) self->stopCartridge();
}

void Tic80View::modalCloseCb(lv_event_t* e) {
    auto* self = static_cast<Tic80View*>(lv_event_get_user_data(e));
    if (self) self->closeFilePickerModal();
}

void Tic80View::modalPinDirCb(lv_event_t* e) {
    auto* self = static_cast<Tic80View*>(lv_event_get_user_data(e));
    if (!self) return;
    s_savedDir = self->m_browseDir;
    self->updateStatusLabel("Carpeta fijada: " + s_savedDir);
}

void Tic80View::browseUpCb(lv_event_t* e) {
    auto* self = static_cast<Tic80View*>(lv_event_get_user_data(e));
    if (!self) return;
    if (self->m_browseDir == "/sdcard" || self->m_browseDir.empty()) return;
    size_t slash = self->m_browseDir.find_last_of('/');
    if (slash == std::string::npos || slash == 0) {
        self->m_browseDir = "/sdcard";
    } else {
        std::string parent = self->m_browseDir.substr(0, slash);
        self->m_browseDir = (parent.size() < 7) ? "/sdcard" : parent;
    }
    self->renderBrowserDir();
}

void Tic80View::browserEntryCb(lv_event_t* e) {
    auto* self = static_cast<Tic80View*>(lv_event_get_user_data(e));
    lv_obj_t* target = static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    if (!self || !target) return;
    size_t idx = static_cast<size_t>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(target)));
    if (idx >= self->m_browserEntries.size()) return;

    const BrowserEntry entry = self->m_browserEntries[idx];
    if (entry.isDir) {
        self->m_browseDir = entry.fullPath;
        self->renderBrowserDir();
    } else {
        self->closeFilePickerModal();
        self->startCartridge(entry.fullPath);
    }
}

void Tic80View::closeFilePickerModal() {
    if (m_modalMask && lv_obj_is_valid(m_modalMask)) {
        lv_obj_delete(m_modalMask);
    }
    m_modalMask = nullptr;
    m_modalTitle = nullptr;
    m_modalList = nullptr;
}

void Tic80View::renderBrowserDir() {
    if (!m_modalList || !lv_obj_is_valid(m_modalList)) return;
    lv_obj_clean(m_modalList);
    m_browserEntries.clear();

    if (m_modalTitle && lv_obj_is_valid(m_modalTitle)) {
        lv_label_set_text(m_modalTitle, m_browseDir.c_str());
    }

    const int32_t dispW = lv_display_get_horizontal_resolution(nullptr);
    const int32_t itemWidthPct = (dispW >= 640) ? 31 : ((dispW >= 400) ? 48 : 100);

    if (m_browseDir != "/sdcard") {
        lv_obj_t* upBtn = lv_button_create(m_modalList);
        lv_obj_set_size(upBtn, LV_PCT(100), 40);
        DefaultTheme::applyButton(upBtn, 8);
        lv_obj_add_flag(upBtn, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
        lv_obj_set_flex_flow(upBtn, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(upBtn, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_hor(upBtn, 10, 0);
        lv_obj_add_event_cb(upBtn, browseUpCb, LV_EVENT_CLICKED, this);

        lv_obj_t* lbl = lv_label_create(upBtn);
        lv_label_set_text(lbl, LV_SYMBOL_LEFT " .. (Subir)");
        lv_obj_set_style_text_color(lbl, lv_color_hex(0x38BDF8), 0);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
    }

    auto raw = cbdos::storage::listDir(m_browseDir.c_str());
    std::vector<BrowserEntry> dirs;
    std::vector<BrowserEntry> files;

    for (const auto& entry : raw) {
        if (entry.name.empty() || entry.name == "." || entry.name == "..") continue;
        std::string full = (m_browseDir == "/") ? ("/" + entry.name) : (m_browseDir + "/" + entry.name);
        if (entry.isDirectory) {
            dirs.push_back({entry.name, full, true});
        } else {
            std::string lower = entry.name;
            std::transform(lower.begin(), lower.end(), lower.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (lower.size() >= 4 && lower.rfind(".tic") == lower.size() - 4) {
                files.push_back({entry.name, full, false});
            }
        }
    }

    auto cmpName = [](const BrowserEntry& a, const BrowserEntry& b) { return a.name < b.name; };
    std::sort(dirs.begin(), dirs.end(), cmpName);
    std::sort(files.begin(), files.end(), cmpName);

    m_browserEntries.insert(m_browserEntries.end(), dirs.begin(), dirs.end());
    m_browserEntries.insert(m_browserEntries.end(), files.begin(), files.end());

    if (m_browserEntries.empty()) {
        lv_obj_t* emptyLbl = lv_label_create(m_modalList);
        lv_label_set_text(emptyLbl, "0 carpetas ni cartuchos .tic en esta ruta");
        lv_obj_set_style_text_color(emptyLbl, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_font(emptyLbl, &lv_font_montserrat_12, 0);
        return;
    }

    for (size_t i = 0; i < m_browserEntries.size(); ++i) {
        const auto& e = m_browserEntries[i];
        lv_obj_t* item = lv_button_create(m_modalList);
        lv_obj_set_size(item, LV_PCT(itemWidthPct), 44);
        DefaultTheme::applyButton(item, 8);
        lv_obj_add_flag(item, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
        lv_obj_set_flex_flow(item, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(item, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_hor(item, 10, 0);
        lv_obj_set_style_pad_column(item, 8, 0);
        lv_obj_set_user_data(item, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
        lv_obj_add_event_cb(item, browserEntryCb, LV_EVENT_CLICKED, this);

        lv_obj_t* icon = lv_label_create(item);
        lv_label_set_text(icon, e.isDir ? LV_SYMBOL_DIRECTORY : LV_SYMBOL_PLAY);
        lv_obj_set_style_text_color(icon, lv_color_hex(e.isDir ? 0xFBBF24 : 0x38B764), 0);

        lv_obj_t* lbl = lv_label_create(item);
        lv_label_set_text(lbl, e.name.c_str());
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_obj_set_flex_grow(lbl, 1);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
    }
}

void Tic80View::showFilePickerModal() {
    closeFilePickerModal();
    hideKeyboard();
    if (!m_container || !lv_obj_is_valid(m_container)) return;

    if (!cbdos::storage::isSdMounted()) {
        cbdos::storage::mountSd();
    }

    m_browseDir = s_savedDir.empty() ? "/sdcard" : s_savedDir;

    m_modalMask = lv_obj_create(m_container);
    lv_obj_add_flag(m_modalMask, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_size(m_modalMask, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(m_modalMask, 0, 0);
    lv_obj_set_style_bg_color(m_modalMask, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(m_modalMask, LV_OPA_70, 0);
    lv_obj_set_style_border_width(m_modalMask, 0, 0);
    lv_obj_set_style_radius(m_modalMask, 0, 0);
    lv_obj_set_style_pad_all(m_modalMask, 0, 0);
    DefaultTheme::disableScroll(m_modalMask);
    lv_obj_move_foreground(m_modalMask);

    lv_obj_t* modal = lv_obj_create(m_modalMask);
    lv_obj_set_size(modal, LV_PCT(82), LV_PCT(84));
    lv_obj_center(modal);
    DefaultTheme::applyRaisedCard(modal, 12);
    lv_obj_set_flex_flow(modal, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(modal, 12, 0);
    lv_obj_set_style_pad_row(modal, 8, 0);
    DefaultTheme::disableScroll(modal);

    lv_obj_t* hdr = lv_obj_create(modal);
    lv_obj_set_size(hdr, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(hdr, 0, 0);
    lv_obj_set_style_border_width(hdr, 0, 0);
    lv_obj_set_style_pad_all(hdr, 0, 0);
    lv_obj_set_style_pad_column(hdr, 6, 0);
    lv_obj_set_flex_flow(hdr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(hdr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(hdr);

    m_modalTitle = lv_label_create(hdr);
    lv_label_set_text(m_modalTitle, m_browseDir.c_str());
    lv_label_set_long_mode(m_modalTitle, LV_LABEL_LONG_DOT);
    lv_obj_set_flex_grow(m_modalTitle, 1);
    lv_obj_set_style_text_color(m_modalTitle, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(m_modalTitle, &lv_font_montserrat_14, 0);

    lv_obj_t* btnPin = lv_button_create(hdr);
    lv_obj_set_size(btnPin, LV_SIZE_CONTENT, 32);
    lv_obj_set_style_pad_hor(btnPin, 10, 0);
    lv_obj_set_style_bg_color(btnPin, lv_color_hex(0x0F766E), 0);
    lv_obj_set_style_radius(btnPin, 6, 0);
    lv_obj_t* lp = lv_label_create(btnPin);
    lv_label_set_text(lp, "Fijar");
    lv_obj_set_style_text_font(lp, &lv_font_montserrat_12, 0);
    lv_obj_center(lp);
    lv_obj_add_event_cb(btnPin, modalPinDirCb, LV_EVENT_CLICKED, this);

    lv_obj_t* btnClose = lv_button_create(hdr);
    lv_obj_set_size(btnClose, 34, 34);
    DefaultTheme::applyButton(btnClose, 17);
    lv_obj_t* lx = lv_label_create(btnClose);
    lv_label_set_text(lx, LV_SYMBOL_CLOSE);
    lv_obj_center(lx);
    lv_obj_add_event_cb(btnClose, modalCloseCb, LV_EVENT_CLICKED, this);

    m_modalList = lv_obj_create(modal);
    lv_obj_set_width(m_modalList, LV_PCT(100));
    lv_obj_set_flex_grow(m_modalList, 1);
    DefaultTheme::applySunkenCard(m_modalList, 8);
    // applySunkenCard disables scrolling; re-enable vertical scroll and multi-column wrap grid.
    lv_obj_add_flag(m_modalList, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(m_modalList, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(m_modalList, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_flex_flow(m_modalList, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(m_modalList, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_all(m_modalList, 8, 0);
    lv_obj_set_style_pad_column(m_modalList, 8, 0);
    lv_obj_set_style_pad_row(m_modalList, 8, 0);

    renderBrowserDir();
}

} // namespace ui
} // namespace cbdos
