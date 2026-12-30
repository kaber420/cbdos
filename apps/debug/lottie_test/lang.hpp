#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace lottie_test {
namespace lang {

enum class Key : uint16_t {
    APP_LOTTIE,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_LOTTIE: return "Lottie Test";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_LOTTIE: return "Lottie Test";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace lottie_test
} // namespace apps
} // namespace cbdos
