#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace cartridge {
namespace lang {

enum class Key : uint16_t {
    APP_CARTRIDGE,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_CARTRIDGE: return "Cartridges";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_CARTRIDGE: return "Cartuchos";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace cartridge
} // namespace apps
} // namespace cbdos
