#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace radio {
namespace lang {

enum class Key : uint16_t {
    APP_RADIO,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_RADIO: return "Online Radio";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_RADIO: return "Radio Online";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace radio
} // namespace apps
} // namespace cbdos
