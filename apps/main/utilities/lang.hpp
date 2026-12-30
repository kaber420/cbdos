#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace utilities {
namespace lang {

enum class Key : uint16_t {
    APP_UTILITIES,
    UTIL_TITLE,
    UTIL_NOTES,
    UTIL_CALC,
    UTIL_SW,
    UTIL_POMO,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_UTILITIES: return "Utilities";
            case Key::UTIL_TITLE: return "Utilities";
            case Key::UTIL_NOTES: return "Notes";
            case Key::UTIL_CALC: return "Calc";
            case Key::UTIL_SW: return "Stopwatch";
            case Key::UTIL_POMO: return "Pomodoro";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_UTILITIES: return "Utilidades";
        case Key::UTIL_TITLE: return "Utilidades";
        case Key::UTIL_NOTES: return "Notas";
        case Key::UTIL_CALC: return "Calc";
        case Key::UTIL_SW: return "Crono";
        case Key::UTIL_POMO: return "Pomodoro";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace utilities
} // namespace apps
} // namespace cbdos
