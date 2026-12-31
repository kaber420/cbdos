#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace camera {
namespace lang {

enum class Key : uint16_t {
    APP_CAMERA,
    REQUESTING,
    NO_CAMERA,
    BLOCKED_POLICY,
    BUSY,
    DENIED_OR_ERROR,
    SESSION_STOPPED,
    GALLERY,
    RETRY,
    PHOTO_SAVED,
    SD_NOT_MOUNTED,
    SAVE_ERROR,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_CAMERA:      return "Camera";
            case Key::REQUESTING:      return "Requesting camera access...";
            case Key::NO_CAMERA:       return "Camera hardware not available";
            case Key::BLOCKED_POLICY:  return "Camera blocked by global policy";
            case Key::BUSY:            return "Camera busy with another app";
            case Key::DENIED_OR_ERROR: return "Access denied or CSI error";
            case Key::SESSION_STOPPED: return "Camera session stopped";
            case Key::GALLERY:         return "Gallery";
            case Key::RETRY:           return "Resume";
            case Key::PHOTO_SAVED:     return "Photo saved";
            case Key::SD_NOT_MOUNTED:  return "Insert MicroSD to save photos";
            case Key::SAVE_ERROR:      return "Error saving photo";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_CAMERA:      return "Cámara";
        case Key::REQUESTING:      return "Solicitando acceso a cámara...";
        case Key::NO_CAMERA:       return "Hardware de cámara no disponible";
        case Key::BLOCKED_POLICY:  return "Cámara bloqueada por política global";
        case Key::BUSY:            return "Cámara ocupada por otra app";
        case Key::DENIED_OR_ERROR: return "Acceso denegado o error CSI";
        case Key::SESSION_STOPPED: return "Sesión de cámara detenida";
        case Key::GALLERY:         return "Galería";
        case Key::RETRY:           return "Reanudar";
        case Key::PHOTO_SAVED:     return "Foto guardada";
        case Key::SD_NOT_MOUNTED:  return "Inserta MicroSD para guardar fotos";
        case Key::SAVE_ERROR:      return "Error al guardar foto";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace camera
} // namespace apps
} // namespace cbdos
