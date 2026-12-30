#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace hid {
namespace lang {

enum class Key : uint16_t {
    APP_HID,
    HID_TITLE,
    HID_BTN_TEST,
    HID_TAB_KB,
    HID_TAB_PAD,
    HID_TAB_DECK,
    HID_BTN_CLEAR,
    HID_KB_PH,
    HID_PAD_HINT,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_HID: return "HID Control";
            case Key::HID_TITLE: return "HID Control / BadUSB";
            case Key::HID_BTN_TEST: return "Test Injection";
            case Key::HID_TAB_KB: return "Keyboard";
            case Key::HID_TAB_PAD: return "Touchpad";
            case Key::HID_TAB_DECK: return "Deck";
            case Key::HID_BTN_CLEAR: return "Clear";
            case Key::HID_KB_PH: return "LIVE Keyboard: type to send to PC...";
            case Key::HID_PAD_HINT: return "Drag to move  -  tap = left click";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_HID: return "HID Control";
        case Key::HID_TITLE: return "Control HID / BadUSB";
        case Key::HID_BTN_TEST: return "Probar Inyeccion";
        case Key::HID_TAB_KB: return "Teclado";
        case Key::HID_TAB_PAD: return "Touchpad";
        case Key::HID_TAB_DECK: return "Deck";
        case Key::HID_BTN_CLEAR: return "Limpiar";
        case Key::HID_KB_PH: return "Teclado LIVE: pulsa y sale en el PC...";
        case Key::HID_PAD_HINT: return "Arrastra para mover  -  tap = click izq.";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace hid
} // namespace apps
} // namespace cbdos
