#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace browser {
namespace lang {

enum class Key : uint16_t {
    APP_BROWSER,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_BROWSER: return "Browser";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_BROWSER: return "Navegador";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace browser
} // namespace apps
} // namespace cbdos
