#pragma once

#include "cbdos/language.hpp"
#include <cstdint>
#include <lvgl.h>

namespace cbdos {
namespace music {
namespace lang {

enum class Str : uint16_t {
    APP_TITLE,      // "Musica" / "Music"
    TITLE,          // "Musica SD" / "SD Music"
    SELECT_TRACK,   // "Selecciona una cancion" / "Select a track"
    UNKNOWN_ARTIST, // "Artista desconocido" / "Unknown artist"
    EMPTY_SD,       // Mensaje de MicroSD sin canciones
    PLAYING,        // "Reproduciendo..." / "Playing..."
    PAUSED,         // "En Pausa" / "Paused"
    READY,          // "Listo" / "Ready"
    TRACKS_COUNT,   // Formato "%u pistas" / "%u tracks"
    COUNT
};

inline const char* tr(Str id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);

    if (isEn) {
        switch (id) {
            case Str::APP_TITLE:      return "Music";
            case Str::TITLE:          return "SD Music";
            case Str::SELECT_TRACK:   return "Select a track";
            case Str::UNKNOWN_ARTIST: return "Unknown artist";
            case Str::EMPTY_SD:       return "No songs found on MicroSD\n(Copy .mp3 files to /sdcard or /sdcard/musica)";
            case Str::PLAYING:        return "Playing";
            case Str::PAUSED:         return "Paused";
            case Str::READY:          return "Ready";
            case Str::TRACKS_COUNT:   return "%u tracks";
            default: break;
        }
    }

    // Default / Spanish (sin acentos para fuentes montserrat)
    switch (id) {
        case Str::APP_TITLE:      return "Musica";
        case Str::TITLE:          return "Musica SD";
        case Str::SELECT_TRACK:   return "Selecciona una cancion";
        case Str::UNKNOWN_ARTIST: return "Artista desconocido";
        case Str::EMPTY_SD:       return "No se encontraron canciones en la MicroSD\n(Copia archivos .mp3 en /sdcard o /sdcard/musica)";
        case Str::PLAYING:        return "Reproduciendo";
        case Str::PAUSED:         return "En Pausa";
        case Str::READY:          return "Listo";
        case Str::TRACKS_COUNT:   return "%u pistas";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace music
} // namespace cbdos
