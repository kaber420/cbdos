#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace lua_runner {
namespace lang {

enum class Key : uint16_t {
    APP_LUA,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_LUA: return "Lua Runner";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_LUA: return "Lua Runner";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace lua_runner
} // namespace apps
} // namespace cbdos
