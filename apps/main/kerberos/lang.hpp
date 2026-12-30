#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace kerberos {
namespace lang {

enum class Key : uint16_t {
    APP_KERBEROS,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_KERBEROS: return "Kerberos FIDO";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_KERBEROS: return "Kerberos FIDO";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace kerberos
} // namespace apps
} // namespace cbdos
