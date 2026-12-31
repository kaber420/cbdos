#include "Tic80Runtime.hpp"
#include "cbdos/memory.hpp"
#include "cbdos/storage.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
#include "tic80.h"
#include "core/core.h"
#include "tic80_cbdos_port.h"
#include "esp_timer.h"

void* tic80_cbdos_alloc(size_t size) {
    if (size == 0) return nullptr;
    void* p = cbdos::mem::alloc_psram(size);
    if (!p) p = malloc(size);
    return p;
}

void* tic80_cbdos_realloc(void* ptr, size_t size) {
    if (!ptr) return tic80_cbdos_alloc(size);
    if (size == 0) {
        cbdos::mem::free_mem(ptr);
        return nullptr;
    }
    void* p = cbdos::mem::realloc_psram(ptr, size);
    if (!p) p = realloc(ptr, size);
    return p;
}

void tic80_cbdos_free(void* ptr) {
    if (ptr) {
        cbdos::mem::free_mem(ptr);
    }
}
} // extern "C"

namespace cbdos {
namespace tic80 {

static Tic80Runtime* s_activeInstance = nullptr;
static std::string s_callbackError;
static bool s_callbackExit = false;

static u64 cbdosCounter(void*) {
    return static_cast<u64>(esp_timer_get_time());
}

static u64 cbdosFreq(void*) {
    return 1000000ULL;
}

static inline uint16_t bgraBytesToRgb565(uint32_t p) {
    // With TIC80_PIXEL_COLOR_BGRA8888, bytes in memory are [B, G, R, 0xFF].
    // On little-endian RISC-V, uint32_t value is 0xFFRRGGBB.
    return static_cast<uint16_t>(
        ((p >> 8) & 0xF800u) |
        ((p >> 5) & 0x07E0u) |
        ((p >> 3) & 0x001Fu)
    );
}

static std::string extractFileName(const std::string& path) {
    size_t pos = path.find_last_of("/\\");
    return (pos == std::string::npos) ? path : path.substr(pos + 1);
}

uint8_t Tic80Runtime::charToTicKey(char c) {
    if (c >= 'a' && c <= 'z') return static_cast<uint8_t>(tic_key_a + (c - 'a'));
    if (c >= 'A' && c <= 'Z') return static_cast<uint8_t>(tic_key_a + (c - 'A'));
    if (c >= '0' && c <= '9') return static_cast<uint8_t>(tic_key_0 + (c - '0'));
    switch (c) {
        case ' ':  return static_cast<uint8_t>(tic_key_space);
        case '\n':
        case '\r': return static_cast<uint8_t>(tic_key_return);
        case '\b':
        case 0x7F: return static_cast<uint8_t>(tic_key_backspace);
        case '\t': return static_cast<uint8_t>(tic_key_tab);
        case '-':  return static_cast<uint8_t>(tic_key_minus);
        case '=':  return static_cast<uint8_t>(tic_key_equals);
        case '.':  return static_cast<uint8_t>(tic_key_period);
        case ',':  return static_cast<uint8_t>(tic_key_comma);
        case '/':  return static_cast<uint8_t>(tic_key_slash);
        default:   return static_cast<uint8_t>(tic_key_unknown);
    }
}

static bool isNonLuaCartridgeCode(const char* code) {
    if (!code || !code[0]) return false;
    // Skip leading whitespace
    while (*code == ' ' || *code == '\t' || *code == '\r' || *code == '\n') {
        ++code;
    }
    // JavaScript / Wren / Squirrel / Gravity style comments
    if (code[0] == '/' && code[1] == '/') return true;
    // Check explicit script metatag if present
    const char* tag = std::strstr(code, "script:");
    if (tag && (tag - code) < 512) {
        tag += 7;
        while (*tag == ' ' || *tag == '\t') ++tag;
        if (std::strncmp(tag, "lua", 3) != 0) {
            return true;
        }
    }
    return false;
}

Tic80Runtime::Tic80Runtime()
    : m_tic(nullptr),
      m_loaded(false),
      m_exitRequested(false) {
}

Tic80Runtime::~Tic80Runtime() {
    unload();
}

void Tic80Runtime::onTrace(const char* text, uint8_t color) {
    (void)color;
    if (text) {
        printf("[TIC-80] %s\n", text);
    }
}

void Tic80Runtime::onError(const char* info) {
    const char* msg = info ? info : "Unknown TIC-80 runtime error";
    printf("[TIC-80 ERROR] %s\n", msg);
    s_callbackError = msg;
}

void Tic80Runtime::onExit() {
    s_callbackExit = true;
}

bool Tic80Runtime::loadCartridge(const std::string& path) {
    unload();
    m_lastError.clear();
    s_callbackError.clear();
    s_callbackExit = false;

    if (path.empty()) {
        m_lastError = "Ruta de cartucho vacia";
        return false;
    }

    // Ensure SD is mounted if reading from /sdcard, then read straight into PSRAM
    // (supports /sdcard, /spiffs and /usb with zero internal SRAM copy).
    if (path.rfind("/sdcard", 0) == 0 && !cbdos::storage::isSdMounted()) {
        cbdos::storage::mountSd();
    }

    FILE* f = fopen(path.c_str(), "rb");
    if (!f) {
        m_lastError = "No se pudo abrir: " + extractFileName(path);
        return false;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        m_lastError = "Error leyendo tamano: " + extractFileName(path);
        return false;
    }
    long rawSize = ftell(f);
    if (rawSize <= 0 || static_cast<size_t>(rawSize) > MAX_CART_BYTES) {
        fclose(f);
        m_lastError = "Cartucho invalido (max 512 KB)";
        return false;
    }
    fseek(f, 0, SEEK_SET);

    const size_t fileSize = static_cast<size_t>(rawSize);
    uint8_t* cartBuf = static_cast<uint8_t*>(tic80_cbdos_alloc(fileSize));
    if (!cartBuf) {
        fclose(f);
        m_lastError = "Sin memoria PSRAM para cargar el cartucho";
        return false;
    }

    size_t bytesRead = fread(cartBuf, 1, fileSize, f);
    fclose(f);
    if (bytesRead != fileSize) {
        tic80_cbdos_free(cartBuf);
        m_lastError = "Error leyendo: " + extractFileName(path);
        return false;
    }

    // BGRA8888 writes [B, G, R, 0xFF] bytes -> 0xFFRRGGBB on little-endian RISC-V.
    ::tic80* tic = tic80_create(TIC80_SAMPLERATE, TIC80_PIXEL_COLOR_BGRA8888);
    if (!tic) {
        tic80_cbdos_free(cartBuf);
        m_lastError = "Fallo al inicializar tic80core en PSRAM";
        return false;
    }

    tic->callback.trace = &Tic80Runtime::onTrace;
    tic->callback.error = &Tic80Runtime::onError;
    tic->callback.exit  = &Tic80Runtime::onExit;

    s_activeInstance = this;
    tic80_load(tic, cartBuf, static_cast<s32>(fileSize));
    tic80_cbdos_free(cartBuf);

    if (!s_callbackError.empty()) {
        m_lastError = s_callbackError;
        tic80_delete(tic);
        s_activeInstance = nullptr;
        return false;
    }

    tic_core* core = reinterpret_cast<tic_core*>(tic);
    if (isNonLuaCartridgeCode(core->memory.cart.code.data)) {
        m_lastError = "Cartucho no es Lua (solo TIC-80 Lua)";
        tic80_delete(tic);
        s_activeInstance = nullptr;
        return false;
    }

    m_tic = tic;
    m_cartPath = path;
    m_cartName = extractFileName(path);
    m_loaded = true;
    m_exitRequested = false;

    printf("[TIC-80] Cartucho cargado: %s (%zu bytes)\n", m_cartName.c_str(), fileSize);
    return true;
}

void Tic80Runtime::unload() {
    if (m_tic) {
        ::tic80* tic = static_cast<::tic80*>(m_tic);
        tic80_delete(tic);
        m_tic = nullptr;
    }
    if (s_activeInstance == this) {
        s_activeInstance = nullptr;
    }
    m_loaded = false;
    m_exitRequested = false;
    m_cartPath.clear();
    m_cartName.clear();
}

void Tic80Runtime::reset() {
    if (!m_loaded || !m_tic) return;
    s_callbackError.clear();
    s_callbackExit = false;
    m_exitRequested = false;
    m_lastError.clear();

    tic_core* core = reinterpret_cast<tic_core*>(m_tic);
    tic_api_reset(reinterpret_cast<tic_mem*>(core));
}

bool Tic80Runtime::tick(const Tic80Input& in, uint16_t* outRgb565, int outW, int outH, int scale) {
    if (!m_loaded || !m_tic) return false;

    ::tic80* tic = static_cast<::tic80*>(m_tic);
    tic_core* core = reinterpret_cast<tic_core*>(tic);

    // Reset anti-infinite-loop instruction budget for this frame
    tic80_lua_reset_hook(core);

    tic80_input input{};
    input.gamepads.first.data = in.gamepad;
    input.mouse.x = static_cast<u8>(in.mouseX + TIC80_MARGIN_LEFT);
    input.mouse.y = static_cast<u8>(in.mouseY + TIC80_MARGIN_TOP);
    input.mouse.left = in.mouseLeft ? 1 : 0;
    input.keyboard.keys[0] = in.keyCode;

    s_activeInstance = this;
    s_callbackError.clear();

    tic80_tick(tic, input, cbdosCounter, cbdosFreq);

    if (s_callbackExit) {
        m_exitRequested = true;
        return false;
    }

    if (!s_callbackError.empty()) {
        m_lastError = s_callbackError;
        return false;
    }

    if (outRgb565 && tic->screen) {
        const u32* srcBase = tic->screen + TIC80_MARGIN_TOP * TIC80_FULLWIDTH + TIC80_MARGIN_LEFT;

        if (scale == 2 && outW >= SCREEN_W * 2 && outH >= SCREEN_H * 2) {
            for (int y = 0; y < SCREEN_H; ++y) {
                const u32* srcRow = srcBase + y * TIC80_FULLWIDTH;
                uint16_t* dstRow0 = outRgb565 + (y * 2) * outW;
                uint16_t* dstRow1 = dstRow0 + outW;
                for (int x = 0; x < SCREEN_W; ++x) {
                    const uint16_t c = bgraBytesToRgb565(srcRow[x]);
                    const int dx = x * 2;
                    dstRow0[dx]     = c;
                    dstRow0[dx + 1] = c;
                    dstRow1[dx]     = c;
                    dstRow1[dx + 1] = c;
                }
            }
        } else if (outW >= SCREEN_W && outH >= SCREEN_H) {
            for (int y = 0; y < SCREEN_H; ++y) {
                const u32* srcRow = srcBase + y * TIC80_FULLWIDTH;
                uint16_t* dstRow = outRgb565 + y * outW;
                for (int x = 0; x < SCREEN_W; ++x) {
                    dstRow[x] = bgraBytesToRgb565(srcRow[x]);
                }
            }
        }
    }

    return true;
}

} // namespace tic80
} // namespace cbdos
