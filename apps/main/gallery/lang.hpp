#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace gallery {
namespace lang {

enum class Key : uint16_t {
    APP_GALLERY,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_GALLERY: return "Gallery";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_GALLERY: return "Galeria";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace gallery
} // namespace apps
} // namespace cbdos
