#pragma once

#include "cbdos/http.hpp"
#include <lvgl.h>
#include <cstdint>

namespace cbdos {
namespace ui {
namespace restprober {

// Paleta cromática Cyberdeck alineada con DefaultTheme
static constexpr uint32_t kColBgCard    = 0x1B1E29;
static constexpr uint32_t kColBgSunken  = 0x11131A;
static constexpr uint32_t kColBorder    = 0x3B4252;
static constexpr uint32_t kColAccent    = 0x00F5D4;
static constexpr uint32_t kColGreen     = 0x10B981;
static constexpr uint32_t kColBlue      = 0x3B82F6;
static constexpr uint32_t kColYellow    = 0xF59E0B;
static constexpr uint32_t kColRed       = 0xEF4444;
static constexpr uint32_t kColPurple    = 0x8B5CF6;
static constexpr uint32_t kColGray      = 0x64748B;
static constexpr uint32_t kColText      = 0xF1F5F9;
static constexpr uint32_t kColTextMuted = 0x94A3B8;

// Compatibilidad dual LVGL 9.5 (ESP32-P4) y 9.6 (ESP32-S3)
#if LV_VERSION_CHECK(9, 6, 0)
inline void setHidden(lv_obj_t* obj, bool hidden) {
    if (!obj) return;
    lv_obj_set_hidden(obj, hidden);
}
#else
inline void setHidden(lv_obj_t* obj, bool hidden) {
    if (!obj) return;
    if (hidden) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}
#endif

inline uint32_t getMethodColor(http::HttpMethod method) {
    switch (method) {
        case http::HttpMethod::Get:    return kColGreen;
        case http::HttpMethod::Post:   return kColBlue;
        case http::HttpMethod::Put:    return kColYellow;
        case http::HttpMethod::Delete: return kColRed;
        case http::HttpMethod::Patch:  return kColPurple;
        case http::HttpMethod::Head:   return kColGray;
        default:                       return kColGreen;
    }
}

inline uint32_t getStatusColor(int statusCode) {
    if (statusCode >= 200 && statusCode < 300) return kColGreen;
    if (statusCode >= 300 && statusCode < 400) return kColBlue;
    if (statusCode >= 400 && statusCode < 500) return kColYellow;
    return kColRed;
}

inline const char* getStatusText(int statusCode) {
    switch (statusCode) {
        case 200: return "OK";
        case 201: return "Created";
        case 202: return "Accepted";
        case 204: return "No Content";
        case 301: return "Moved Perm";
        case 302: return "Found";
        case 304: return "Not Modified";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method N/A";
        case 408: return "Timeout";
        case 409: return "Conflict";
        case 429: return "Rate Limit";
        case 500: return "Server Error";
        case 502: return "Bad Gateway";
        case 503: return "Unavailable";
        case 504: return "GW Timeout";
        default:  return "";
    }
}

inline const char* getTlsReasonText(http::TlsFailureReason reason) {
    switch (reason) {
        case http::TlsFailureReason::CertUntrusted:      return "TLS: certificado no confiable (activa Insecure)";
        case http::TlsFailureReason::CertExpired:        return "TLS: certificado caducado";
        case http::TlsFailureReason::CommonNameMismatch: return "TLS: dominio no coincide con certificado";
        case http::TlsFailureReason::HandshakeFailed:    return "TLS: fallo en handshake cifrado";
        case http::TlsFailureReason::IoTimeout:          return "TLS: timeout de conexion";
        case http::TlsFailureReason::None:
        default:                                         return "";
    }
}

} // namespace restprober
} // namespace ui
} // namespace cbdos
