#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace flasher {
namespace lang {

enum class Key : uint16_t {
    APP_FLASHER,
    FLASH_TITLE,
    FLASH_TARGET,
    FLASH_FIRMWARE,
    FLASH_SELECT_BIN,
    FLASH_BTN_FLASH,
    FLASH_BTN_VERIFY,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_FLASHER: return "Flasher";
            case Key::FLASH_TITLE: return "Universal Flasher";
            case Key::FLASH_TARGET: return "Target MCU:";
            case Key::FLASH_FIRMWARE: return "Firmware (.bin):";
            case Key::FLASH_SELECT_BIN: return "Select BIN...";
            case Key::FLASH_BTN_FLASH: return "Flash";
            case Key::FLASH_BTN_VERIFY: return "Verify";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_FLASHER: return "Flasheador";
        case Key::FLASH_TITLE: return "Flasheador Universal";
        case Key::FLASH_TARGET: return "Target MCU:";
        case Key::FLASH_FIRMWARE: return "Firmware (.bin):";
        case Key::FLASH_SELECT_BIN: return "Seleccionar BIN...";
        case Key::FLASH_BTN_FLASH: return "Flashear";
        case Key::FLASH_BTN_VERIFY: return "Verificar";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace flasher
} // namespace apps
} // namespace cbdos
