#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace cbdos {
namespace flasher {

enum class FlasherStatus {
    Idle,
    EnteringBootloader,
    Connecting,
    Erasing,
    Writing,
    Verifying,
    Success,
    Failed
};

enum class FlasherTransport {
    UART_PINS,      // Conexión por pines GPIO (UART hardware)
    USB_CDC_NATIVE  // Conexión directa por cable USB-C (USB-Serial/JTAG CDC-ACM, CP210x, CH34x)
};

struct WiringItem {
    std::string signal;   // e.g. "TX", "RX", "BOOT", "RST", "USB-C", "Chips"
    std::string host;     // e.g. "GPIO 32 (JP1)", "Puerto OTG", "Manual"
    std::string target;   // e.g. "Target RX", "C6 RX", "CDC / CP210x / CH34x"
};

struct FlasherPinOption {
    int gpio = -1;        // GPIO number (>= 0)
    std::string label;    // e.g. "GPIO 32 (JP1)"
};

struct FlasherHostInfo {
    std::string boardName;
    std::string socName;
    bool hasUsbHost = false;
    bool hasUartPins = false;
};

struct FlasherConfig {
    FlasherTransport transport = FlasherTransport::UART_PINS; // Modo de conexión
    int txPin = -1;                 // Host TX -> Target RX (Solo UART)
    int rxPin = -1;                 // Host RX -> Target TX (Solo UART)
    int bootPin = -1;               // Host GPIO -> Target Boot (IO9/IO0) (-1 si manual)
    int rstPin = -1;                // Host GPIO -> Target Reset/EN (-1 si manual)
    uint32_t baudRate = 115200;     // Velocidad UART / USB
    uint32_t flashOffset = 0x0;     // Offset de flasheo (0x0 o 0x10000)
    std::string binPath = "";       // Ruta del archivo .bin en MicroSD
    std::string presetName = "";
};

struct FlasherPreset {
    std::string id;
    std::string name;
    std::string description;
    std::vector<WiringItem> wiring;
    FlasherConfig config;
    bool isManual = false;
};

using FlasherProgressCb = std::function<void(FlasherStatus status, int percent, const char* message)>;

bool isSupported();
bool isBusy();
FlasherHostInfo getHostInfo();
const std::vector<FlasherPinOption>& getAvailablePins();
const std::vector<FlasherPreset>& getPresets();
FlasherConfig getDefaultConfig();
bool startFlash(const FlasherConfig& config, FlasherProgressCb progressCb = nullptr);
bool startFlash(FlasherProgressCb progressCb = nullptr);

} // namespace flasher
} // namespace cbdos
