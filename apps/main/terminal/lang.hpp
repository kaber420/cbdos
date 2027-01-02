#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace terminal {
namespace lang {

enum class Key : uint16_t {
    APP_TERMINAL,
    TERM_TITLE,
    TERM_MODE,
    TERM_MODE_UART,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_TERMINAL: return "Terminal";
            case Key::TERM_TITLE: return "Universal Terminal";
            case Key::TERM_MODE: return "Mode:";
            case Key::TERM_MODE_UART: return "Local Shell (CBDos)\nUART / USB Serial\nRemote SSH (Wi-Fi)";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_TERMINAL: return "Terminal";
        case Key::TERM_TITLE: return "Terminal Universal";
        case Key::TERM_MODE: return "Modo:";
        case Key::TERM_MODE_UART: return "Shell Local (CBDos)\nUART / USB Serie\nSSH Remoto (Wi-Fi)";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace terminal
} // namespace apps
} // namespace cbdos
