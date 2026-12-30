#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace meshcore {
namespace lang {

enum class Key : uint16_t {
    APP_MESHCORE,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_MESHCORE: return "MeshCore";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_MESHCORE: return "MeshCore";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace meshcore
} // namespace apps
} // namespace cbdos
