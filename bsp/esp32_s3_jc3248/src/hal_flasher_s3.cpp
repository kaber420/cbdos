#include "cbdos_build_profile.h"
#if CBDOS_FEATURE_FLASHER

#include "cbdos/flasher.hpp"
#include "cbdos_device_tree.h"
#include <cstdio>

namespace cbdos {
namespace flasher {

namespace {

std::string formatGpioLabel(int gpio) {
    char buf[64];
    const char* hdr = cbdos::board::flasher::HEADER_NAME;
    if (hdr && hdr[0] != '\0') {
        snprintf(buf, sizeof(buf), "GPIO %d (%s)", gpio, hdr);
    } else {
        snprintf(buf, sizeof(buf), "GPIO %d", gpio);
    }
    return std::string(buf);
}

void addPinIfUnique(std::vector<FlasherPinOption>& list, int gpio, const std::string& label) {
    if (gpio < 0) return;
    for (const auto& opt : list) {
        if (opt.gpio == gpio) return;
    }
    list.push_back({gpio, label});
}

struct FlasherS3State {
    FlasherHostInfo hostInfo;
    std::vector<FlasherPinOption> availablePins;
    std::vector<FlasherPreset> presets;

    FlasherS3State() {
        namespace brd = cbdos::board;
        namespace fl = cbdos::board::flasher;

        if (fl::PIN_TX >= 0) {
            addPinIfUnique(availablePins, fl::PIN_TX, formatGpioLabel(fl::PIN_TX));
        }
        if (fl::PIN_RX >= 0) {
            addPinIfUnique(availablePins, fl::PIN_RX, formatGpioLabel(fl::PIN_RX));
        }
        for (int pin : brd::EXPANSION_PINS) {
            addPinIfUnique(availablePins, pin, formatGpioLabel(pin));
        }
        if (fl::DEFAULT_BOOT >= 0) {
            addPinIfUnique(availablePins, fl::DEFAULT_BOOT, "GPIO " + std::to_string(fl::DEFAULT_BOOT) + " (BOOT)");
        }

        hostInfo.boardName = brd::BOARD_NAME;
        hostInfo.socName = brd::SOC_TYPE;
        hostInfo.hasUsbHost = fl::HAS_USB_HOST;
        hostInfo.hasUartPins = (availablePins.size() >= 2);

        if (fl::HAS_USB_HOST) {
            FlasherPreset pUsb;
            pUsb.id = "usb_host";
            pUsb.name = "USB Host (Cable USB-C)";
            pUsb.description = "";
            pUsb.wiring.clear();
            pUsb.config.transport = FlasherTransport::USB_CDC_NATIVE;
            pUsb.config.txPin = -1;
            pUsb.config.rxPin = -1;
            pUsb.config.bootPin = -1;
            pUsb.config.rstPin = -1;
            pUsb.config.baudRate = 115200;
            pUsb.config.flashOffset = 0x0;
            pUsb.config.binPath = "";
            pUsb.config.presetName = pUsb.name;
            pUsb.isManual = false;
            presets.push_back(pUsb);
        }

        if (fl::DEFAULT_TX >= 0 && fl::DEFAULT_RX >= 0) {
            FlasherPreset pExt;
            pExt.id = "uart_external";
            std::string hdr = fl::HEADER_NAME;
            pExt.name = hdr.empty() ? "UART Externo" : ("UART Externo (" + hdr + ")");
            pExt.description = "Flasheo de cualquier ESP por pines UART.";
            pExt.wiring = {
                {"TX", formatGpioLabel(fl::DEFAULT_TX), "Target RX"},
                {"RX", formatGpioLabel(fl::DEFAULT_RX), "Target TX"},
                {"BOOT", (fl::DEFAULT_BOOT >= 0) ? ("GPIO " + std::to_string(fl::DEFAULT_BOOT)) : "Manual", "Target IO0/IO9"},
                {"RST", (fl::DEFAULT_RST >= 0) ? formatGpioLabel(fl::DEFAULT_RST) : "Manual", "Target EN/RST"},
                {"GND", "Comun", "Target GND"}
            };
            pExt.config.transport = FlasherTransport::UART_PINS;
            pExt.config.txPin = fl::DEFAULT_TX;
            pExt.config.rxPin = fl::DEFAULT_RX;
            pExt.config.bootPin = fl::DEFAULT_BOOT;
            pExt.config.rstPin = fl::DEFAULT_RST;
            pExt.config.baudRate = 115200;
            pExt.config.flashOffset = 0x0;
            pExt.config.binPath = "";
            pExt.config.presetName = pExt.name;
            pExt.isManual = false;
            presets.push_back(pExt);
        }

        if (availablePins.size() >= 2 || presets.empty()) {
            FlasherPreset pMan;
            pMan.id = "manual_uart";
            pMan.name = "Manual (UART)";
            pMan.description = "Selecciona manualmente los pines GPIO y velocidad.";
            pMan.config.transport = FlasherTransport::UART_PINS;
            pMan.config.txPin = (fl::DEFAULT_TX >= 0) ? fl::DEFAULT_TX : (availablePins.size() > 0 ? availablePins[0].gpio : -1);
            pMan.config.rxPin = (fl::DEFAULT_RX >= 0) ? fl::DEFAULT_RX : (availablePins.size() > 1 ? availablePins[1].gpio : -1);
            pMan.config.bootPin = fl::DEFAULT_BOOT;
            pMan.config.rstPin = fl::DEFAULT_RST;
            pMan.config.baudRate = 115200;
            pMan.config.flashOffset = 0x0;
            pMan.config.binPath = "";
            pMan.config.presetName = pMan.name;
            pMan.isManual = true;
            presets.push_back(pMan);
        }
    }
};

FlasherS3State& getState() {
    static FlasherS3State state;
    return state;
}

} // namespace

bool isSupported() {
    return true;
}

bool isBusy() {
    return false;
}

FlasherHostInfo getHostInfo() {
    return getState().hostInfo;
}

const std::vector<FlasherPinOption>& getAvailablePins() {
    return getState().availablePins;
}

const std::vector<FlasherPreset>& getPresets() {
    return getState().presets;
}

FlasherConfig getDefaultConfig() {
    const auto& presets = getState().presets;
    if (!presets.empty()) {
        return presets[0].config;
    }
    return FlasherConfig();
}

bool startFlash(const FlasherConfig& config, FlasherProgressCb progressCb) {
    if (progressCb) {
        progressCb(FlasherStatus::Failed, 0, "Flasheador hardware UART en S3 en desarrollo");
    }
    return false;
}

bool startFlash(FlasherProgressCb progressCb) {
    return startFlash(getDefaultConfig(), progressCb);
}

} // namespace flasher
} // namespace cbdos

#endif // CBDOS_FEATURE_FLASHER
