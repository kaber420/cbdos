#pragma once

#include <cstdint>
#include <string>

namespace cbdos {
namespace tic80 {

// Bitmask matching TIC-80 gamepad layout (little-endian)
enum GamepadBit : uint8_t {
    BTN_UP    = 1u << 0,
    BTN_DOWN  = 1u << 1,
    BTN_LEFT  = 1u << 2,
    BTN_RIGHT = 1u << 3,
    BTN_A     = 1u << 4,
    BTN_B     = 1u << 5,
    BTN_X     = 1u << 6,
    BTN_Y     = 1u << 7,
};

struct Tic80Input {
    uint8_t gamepad = 0;
    uint8_t mouseX = 0;     // 0..239
    uint8_t mouseY = 0;     // 0..135
    bool    mouseLeft = false;
    uint8_t keyCode = 0;    // TIC-80 tic_key enum (0 = none)
};

class Tic80Runtime {
public:
    static constexpr int SCREEN_W = 240;
    static constexpr int SCREEN_H = 136;
    static constexpr size_t MAX_CART_BYTES = 512 * 1024;

    Tic80Runtime();
    ~Tic80Runtime();

    Tic80Runtime(const Tic80Runtime&) = delete;
    Tic80Runtime& operator=(const Tic80Runtime&) = delete;

    // 100% lazy: allocates PSRAM and creates tic80core + sandboxed Lua VM only when called.
    bool loadCartridge(const std::string& path);

    // Destroys tic80core + Lua VM and frees 100% of PSRAM resources.
    void unload();

    // Resets the currently loaded cartridge.
    void reset();

    // Advances one frame and converts TIC-80 240x136 framebuffer to RGB565 (scale 1 or 2).
    bool tick(const Tic80Input& in, uint16_t* outRgb565, int outW, int outH, int scale);

    // Maps an ASCII character (plus '\n', '\b', ' ') to TIC-80 tic_key enum.
    static uint8_t charToTicKey(char c);

    bool isLoaded() const { return m_loaded; }
    bool exitRequested() const { return m_exitRequested; }
    const std::string& getCartName() const { return m_cartName; }
    const std::string& getLastError() const { return m_lastError; }

private:
    static void onTrace(const char* text, uint8_t color);
    static void onError(const char* info);
    static void onExit();

    void* m_tic; // tic80*
    bool m_loaded;
    bool m_exitRequested;
    std::string m_cartPath;
    std::string m_cartName;
    std::string m_lastError;
};

} // namespace tic80
} // namespace cbdos
