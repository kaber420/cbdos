#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace recorder {
namespace lang {

enum class Key : uint16_t {
    APP_RECORDER,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_RECORDER: return "Recorder";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_RECORDER: return "Grabadora";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace recorder
} // namespace apps
} // namespace cbdos
