#include "cbdos_build_profile.h"
#if CBDOS_FEATURE_FLASHER

#include "hal_flasher_p4.hpp"
#include "usb_cdc_loader_port.hpp"
#include "cbdos/flasher.hpp"
#include "cbdos_device_tree.h"
#include <esp_loader.h>
#include <esp_loader_io.h>
#include <esp32_port.h>

#include <driver/uart.h>
#include <driver/gpio.h>

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

static const char* TAG_FLASHER = "HAL_FLASHER_P4";

#define UART_PORT_NUM       UART_NUM_1

namespace cbdos {
namespace system {

static std::string formatGpioLabel(int gpio) {
    char buf[64];
    const char* hdr = cbdos::board::flasher::HEADER_NAME;
    if (hdr && hdr[0] != '\0') {
        snprintf(buf, sizeof(buf), "GPIO %d (%s)", gpio, hdr);
    } else {
        snprintf(buf, sizeof(buf), "GPIO %d", gpio);
    }
    return std::string(buf);
}

static void addPinIfUnique(std::vector<cbdos::flasher::FlasherPinOption>& list, int gpio, const std::string& label) {
    if (gpio < 0) return;
    for (const auto& opt : list) {
        if (opt.gpio == gpio) return;
    }
    list.push_back({gpio, label});
}

FlasherServiceP4::FlasherServiceP4() {
    namespace brd = cbdos::board;
    namespace fl = cbdos::board::flasher;

    // 1. Pines disponibles estrictamente desde el CDT
    for (int pin : brd::EXPANSION_PINS) {
        addPinIfUnique(m_availablePins, pin, formatGpioLabel(pin));
    }
    if (fl::PIN_TX >= 0) {
        addPinIfUnique(m_availablePins, fl::PIN_TX, formatGpioLabel(fl::PIN_TX));
    }
    if (fl::PIN_RX >= 0) {
        addPinIfUnique(m_availablePins, fl::PIN_RX, formatGpioLabel(fl::PIN_RX));
    }
    if (fl::HAS_C6_UART && brd::coprocessor::PIN_RESET >= 0) {
        char buf[64];
        snprintf(buf, sizeof(buf), "GPIO %d (C6 RST)", brd::coprocessor::PIN_RESET);
        addPinIfUnique(m_availablePins, brd::coprocessor::PIN_RESET, std::string(buf));
    }

    // 2. Informacion del host desde el CDT
    m_hostInfo.boardName = brd::BOARD_NAME;
    m_hostInfo.socName = brd::SOC_TYPE;
    m_hostInfo.hasUsbHost = fl::HAS_USB_HOST;
    m_hostInfo.hasUartPins = (m_availablePins.size() >= 2);

    // 3. Presets dinamicos desde el CDT
    if (fl::HAS_USB_HOST) {
        cbdos::flasher::FlasherPreset pUsb;
        pUsb.id = "usb_host";
        pUsb.name = "USB Host (Cable USB-C)";
        pUsb.description = "";
        pUsb.wiring.clear();
        pUsb.config.transport = cbdos::flasher::FlasherTransport::USB_CDC_NATIVE;
        pUsb.config.txPin = -1;
        pUsb.config.rxPin = -1;
        pUsb.config.bootPin = -1;
        pUsb.config.rstPin = -1;
        pUsb.config.baudRate = 115200;
        pUsb.config.flashOffset = 0x0;
        pUsb.config.binPath = "";
        pUsb.config.presetName = pUsb.name;
        pUsb.isManual = false;
        m_presets.push_back(pUsb);
    }

    if (brd::coprocessor::HAS_COPROCESSOR && fl::HAS_C6_UART) {
        cbdos::flasher::FlasherPreset pC6;
        pC6.id = "c6_coprocessor";
        pC6.name = "Coprocesador ESP32-C6";
        pC6.description = "Flasheo del modulo Wi-Fi 6 / BLE integrado.";
        pC6.wiring = {
            {"TX", formatGpioLabel(fl::C6_TX), "C6 RX"},
            {"RX", formatGpioLabel(fl::C6_RX), "C6 TX"},
            {"BOOT", (fl::C6_BOOT >= 0) ? formatGpioLabel(fl::C6_BOOT) : "Manual", "C6 IO9"},
            {"RST", (fl::C6_RST >= 0) ? ("GPIO " + std::to_string(fl::C6_RST) + " (Interno)") : "Manual", "C6 EN"}
        };
        pC6.config.transport = cbdos::flasher::FlasherTransport::UART_PINS;
        pC6.config.txPin = fl::C6_TX;
        pC6.config.rxPin = fl::C6_RX;
        pC6.config.bootPin = fl::C6_BOOT;
        pC6.config.rstPin = fl::C6_RST;
        pC6.config.baudRate = 115200;
        pC6.config.flashOffset = 0x0;
        pC6.config.binPath = "";
        pC6.config.presetName = pC6.name;
        pC6.isManual = false;
        m_presets.push_back(pC6);
    }

    if (fl::DEFAULT_TX >= 0 && fl::DEFAULT_RX >= 0) {
        cbdos::flasher::FlasherPreset pExt;
        pExt.id = "uart_external";
        std::string hdr = fl::HEADER_NAME;
        pExt.name = hdr.empty() ? "UART Externo" : ("UART Externo (" + hdr + ")");
        pExt.description = "Flasheo de cualquier ESP por pines UART.";
        pExt.wiring = {
            {"TX", formatGpioLabel(fl::DEFAULT_TX), "Target RX"},
            {"RX", formatGpioLabel(fl::DEFAULT_RX), "Target TX"},
            {"BOOT", (fl::DEFAULT_BOOT >= 0) ? formatGpioLabel(fl::DEFAULT_BOOT) : "Manual", "Target IO0/IO9"},
            {"RST", (fl::DEFAULT_RST >= 0) ? formatGpioLabel(fl::DEFAULT_RST) : "Manual", "Target EN/RST"},
            {"GND", "Comun", "Target GND"}
        };
        pExt.config.transport = cbdos::flasher::FlasherTransport::UART_PINS;
        pExt.config.txPin = fl::DEFAULT_TX;
        pExt.config.rxPin = fl::DEFAULT_RX;
        pExt.config.bootPin = fl::DEFAULT_BOOT;
        pExt.config.rstPin = fl::DEFAULT_RST;
        pExt.config.baudRate = 115200;
        pExt.config.flashOffset = 0x0;
        pExt.config.binPath = "";
        pExt.config.presetName = pExt.name;
        pExt.isManual = false;
        m_presets.push_back(pExt);
    }

    if (m_availablePins.size() >= 2 || m_presets.empty()) {
        cbdos::flasher::FlasherPreset pMan;
        pMan.id = "manual_uart";
        pMan.name = "Manual (UART)";
        pMan.description = "Selecciona manualmente los pines GPIO y velocidad.";
        pMan.config.transport = cbdos::flasher::FlasherTransport::UART_PINS;
        pMan.config.txPin = (fl::DEFAULT_TX >= 0) ? fl::DEFAULT_TX : (m_availablePins.size() > 0 ? m_availablePins[0].gpio : -1);
        pMan.config.rxPin = (fl::DEFAULT_RX >= 0) ? fl::DEFAULT_RX : (m_availablePins.size() > 1 ? m_availablePins[1].gpio : -1);
        pMan.config.bootPin = fl::DEFAULT_BOOT;
        pMan.config.rstPin = fl::DEFAULT_RST;
        pMan.config.baudRate = 115200;
        pMan.config.flashOffset = 0x0;
        pMan.config.binPath = "";
        pMan.config.presetName = pMan.name;
        pMan.isManual = true;
        m_presets.push_back(pMan);
    }

    if (!m_presets.empty()) {
        m_activeConfig = m_presets[0].config;
    }
}

FlasherServiceP4& FlasherServiceP4::getInstance() {
    static FlasherServiceP4 instance;
    return instance;
}

const std::vector<cbdos::flasher::FlasherPreset>& FlasherServiceP4::getPresets() const {
    return m_presets;
}

cbdos::flasher::FlasherConfig FlasherServiceP4::getDefaultConfig() const {
    if (!m_presets.empty()) {
        return m_presets[0].config;
    }
    return cbdos::flasher::FlasherConfig();
}

cbdos::flasher::FlasherHostInfo FlasherServiceP4::getHostInfo() const {
    return m_hostInfo;
}

const std::vector<cbdos::flasher::FlasherPinOption>& FlasherServiceP4::getAvailablePins() const {
    return m_availablePins;
}

bool FlasherServiceP4::startFlash(const cbdos::flasher::FlasherConfig& config, cbdos::flasher::FlasherProgressCb progressCb) {
    if (m_busy) {
        ESP_LOGW(TAG_FLASHER, "Flasheador ocupado actualmente");
        return false;
    }
    m_activeConfig = config;
    m_busy = true;
    m_cb = progressCb;
    m_status = cbdos::flasher::FlasherStatus::EnteringBootloader;
    m_progress = 0;
    m_message = "Iniciando modo bootloader...";

    if (m_cb) m_cb(m_status, m_progress, m_message.c_str());

    xTaskCreatePinnedToCore(flashTaskWrapper, "flasher_task", 8192, this, 5, nullptr, 0);
    return true;
}

bool FlasherServiceP4::startFlash(cbdos::flasher::FlasherProgressCb progressCb) {
    return startFlash(getDefaultConfig(), progressCb);
}

void FlasherServiceP4::flashTaskWrapper(void* arg) {
    auto* self = static_cast<FlasherServiceP4*>(arg);
    self->runFlashTask();
    vTaskDelete(nullptr);
}

void FlasherServiceP4::runFlashTask() {
    ESP_LOGI(TAG_FLASHER, "=== Iniciando Flasheo Universal [%s] ===", m_activeConfig.presetName.c_str());
    ESP_LOGI(TAG_FLASHER, "Pines: TX=%d, RX=%d, BOOT=%d, RST=%d, Baud=%lu, Offset=0x%lx",
             m_activeConfig.txPin, m_activeConfig.rxPin, m_activeConfig.bootPin,
             m_activeConfig.rstPin, (unsigned long)m_activeConfig.baudRate, (unsigned long)m_activeConfig.flashOffset);

    // 1. Determinar fuente del binario
    const uint8_t* binData = nullptr;
    size_t binSize = 0;
    uint8_t* sdBuf = nullptr;

    if (m_activeConfig.binPath.empty()) {
        m_status = cbdos::flasher::FlasherStatus::Failed;
        m_message = "Selecciona un archivo .bin desde la MicroSD";
        if (m_cb) m_cb(m_status, 0, m_message.c_str());
        m_busy = false;
        return;
    }

    if (!m_activeConfig.binPath.empty()) {
        FILE* fSd = fopen(m_activeConfig.binPath.c_str(), "rb");
        if (fSd) {
            fseek(fSd, 0, SEEK_END);
            binSize = ftell(fSd);
            fseek(fSd, 0, SEEK_SET);
            ESP_LOGI(TAG_FLASHER, "Firmware cargado desde almacenamiento (%s): %u bytes", m_activeConfig.binPath.c_str(), binSize);
            sdBuf = (uint8_t*)malloc(binSize);
            if (sdBuf) {
                fread(sdBuf, 1, binSize, fSd);
                binData = sdBuf;
            }
            fclose(fSd);
        } else {
            ESP_LOGW(TAG_FLASHER, "No se encontro archivo: %s", m_activeConfig.binPath.c_str());
        }
    }

    if (!binData || binSize == 0) {
        m_status = cbdos::flasher::FlasherStatus::Failed;
        char errBuf[128];
        snprintf(errBuf, sizeof(errBuf), "Error: No se encontro el archivo %s en MicroSD", m_activeConfig.binPath.c_str());
        m_message = errBuf;
        if (m_cb) m_cb(m_status, 0, m_message.c_str());
        m_busy = false;
        return;
    }

    // 2. Configurar transporte según el tipo seleccionado (USB Host CDC o UART Pins)
    bool isUsbNative = (m_activeConfig.transport == cbdos::flasher::FlasherTransport::USB_CDC_NATIVE);

    m_status = cbdos::flasher::FlasherStatus::Connecting;
    m_progress = 5;
    m_message = isUsbNative ? "Buscando ESP32 conectado por cable USB-C..." 
                            : "Sincronizando con ROM del microcontrolador objetivo...";
    if (m_cb) m_cb(m_status, m_progress, m_message.c_str());

    if (isUsbNative) {
        if (loader_port_usb_cdc_init(5000) != ESP_LOADER_SUCCESS) {
            m_status = cbdos::flasher::FlasherStatus::Failed;
            m_message = "No se detectó ningún ESP32 en el puerto USB-C (Verifica cable OTG)";
            if (m_cb) m_cb(m_status, 0, m_message.c_str());
            if (sdBuf) free(sdBuf);
            m_busy = false;
            return;
        }
    } else {
        loader_esp32_config_t config = {};
        config.baud_rate = m_activeConfig.baudRate > 0 ? m_activeConfig.baudRate : 115200;
        config.uart_port = UART_PORT_NUM;
        config.uart_rx_pin = static_cast<gpio_num_t>(m_activeConfig.rxPin);
        config.uart_tx_pin = static_cast<gpio_num_t>(m_activeConfig.txPin);
        config.reset_trigger_pin = m_activeConfig.rstPin >= 0 ? static_cast<gpio_num_t>(m_activeConfig.rstPin) : GPIO_NUM_NC;
        config.gpio0_trigger_pin = m_activeConfig.bootPin >= 0 ? static_cast<gpio_num_t>(m_activeConfig.bootPin) : GPIO_NUM_NC;

        if (loader_port_esp32_init(&config) != ESP_LOADER_SUCCESS) {
            m_status = cbdos::flasher::FlasherStatus::Failed;
            m_message = "Fallo al inicializar puerto UART para flasheo";
            if (m_cb) m_cb(m_status, 0, m_message.c_str());
            if (sdBuf) free(sdBuf);
            m_busy = false;
            return;
        }
    }

    // 3. Conectar e identificar chip
    esp_loader_connect_args_t connect_args = ESP_LOADER_CONNECT_DEFAULT();
    connect_args.trials = isUsbNative ? 20 : 15;
    connect_args.sync_timeout = isUsbNative ? 300 : 200;

    esp_loader_error_t err = esp_loader_connect(&connect_args);
    if (err != ESP_LOADER_SUCCESS) {
        ESP_LOGE(TAG_FLASHER, "Fallo esp_loader_connect (err=%d)", err);
        m_status = cbdos::flasher::FlasherStatus::Failed;
        m_message = isUsbNative ? "ESP32 no respondió al bootloader por USB"
                                : "No responde el chip (Verifica conexiones TX/RX/BOOT/VCC)";
        if (m_cb) m_cb(m_status, 0, m_message.c_str());
        if (isUsbNative) loader_port_usb_cdc_deinit();
        else loader_port_esp32_deinit();
        if (sdBuf) free(sdBuf);
        m_busy = false;
        return;
    }

    target_chip_t target = esp_loader_get_target();
    ESP_LOGI(TAG_FLASHER, "Microcontrolador detectado exitosamente! Target chip ID: %d", target);

    // 4. Preparar memoria Flash
    m_status = cbdos::flasher::FlasherStatus::Erasing;
    m_progress = 15;
    m_message = "Preparando memoria Flash...";
    if (m_cb) m_cb(m_status, m_progress, m_message.c_str());

    err = esp_loader_flash_start(m_activeConfig.flashOffset, binSize, 4096);
    if (err != ESP_LOADER_SUCCESS) {
        ESP_LOGE(TAG_FLASHER, "Fallo esp_loader_flash_start (err=%d)", err);
        m_status = cbdos::flasher::FlasherStatus::Failed;
        m_message = "Fallo al preparar sector de Flash";
        if (m_cb) m_cb(m_status, 0, m_message.c_str());
        if (isUsbNative) loader_port_usb_cdc_deinit();
        else loader_port_esp32_deinit();
        if (sdBuf) free(sdBuf);
        m_busy = false;
        return;
    }

    // 5. Grabar payload
    m_status = cbdos::flasher::FlasherStatus::Writing;
    uint32_t written = 0;
    const uint32_t blockSize = 4096;

    while (written < binSize) {
        uint32_t toWrite = binSize - written;
        if (toWrite > blockSize) toWrite = blockSize;

        err = esp_loader_flash_write((void*)(binData + written), toWrite);
        if (err != ESP_LOADER_SUCCESS) {
            ESP_LOGE(TAG_FLASHER, "Fallo esp_loader_flash_write en offset %u (err=%d)", written, err);
            m_status = cbdos::flasher::FlasherStatus::Failed;
            m_message = "Error durante escritura de Flash";
            if (m_cb) m_cb(m_status, 0, m_message.c_str());
            if (isUsbNative) loader_port_usb_cdc_deinit();
            else loader_port_esp32_deinit();
            if (sdBuf) free(sdBuf);
            m_busy = false;
            return;
        }

        written += toWrite;
        m_progress = 15 + (written * 80 / binSize);
        char progMsg[64];
        snprintf(progMsg, sizeof(progMsg), "Escribiendo Flash (%u / %u bytes)...", written, binSize);
        m_message = progMsg;
        if (m_cb) m_cb(m_status, m_progress, m_message.c_str());
    }

    // 6. Finalizar y verificar
    m_status = cbdos::flasher::FlasherStatus::Verifying;
    m_progress = 98;
    m_message = "Verificando integridad y reiniciando chip...";
    if (m_cb) m_cb(m_status, m_progress, m_message.c_str());

    err = esp_loader_flash_finish(true);
    if (err != ESP_LOADER_SUCCESS) {
        ESP_LOGW(TAG_FLASHER, "Aviso esp_loader_flash_finish: %d", err);
    }

    // 7. Liberar puerto y reiniciar el target en modo normal
    if (isUsbNative) {
        loader_port_usb_cdc_reset_target();
        loader_port_usb_cdc_deinit();
    } else {
        loader_port_esp32_deinit();

        if (m_activeConfig.bootPin >= 0) {
            gpio_set_direction(static_cast<gpio_num_t>(m_activeConfig.bootPin), GPIO_MODE_OUTPUT);
            gpio_set_level(static_cast<gpio_num_t>(m_activeConfig.bootPin), 1);
        }

        if (m_activeConfig.rstPin >= 0) {
            gpio_set_direction(static_cast<gpio_num_t>(m_activeConfig.rstPin), GPIO_MODE_OUTPUT);
            gpio_set_level(static_cast<gpio_num_t>(m_activeConfig.rstPin), 0);
            vTaskDelay(pdMS_TO_TICKS(100));
            gpio_set_level(static_cast<gpio_num_t>(m_activeConfig.rstPin), 1);
        }
    }

    if (sdBuf) free(sdBuf);

    m_status = cbdos::flasher::FlasherStatus::Success;
    m_progress = 100;
    m_message = "¡Microcontrolador programado exitosamente al 100%!";
    if (m_cb) m_cb(m_status, m_progress, m_message.c_str());

    ESP_LOGI(TAG_FLASHER, "=== Flasheo Completado con Éxito ===");
    m_busy = false;
}

} // namespace system

namespace flasher {

bool isSupported() {
    return true;
}

bool isBusy() {
    return system::FlasherServiceP4::getInstance().isBusy();
}

FlasherHostInfo getHostInfo() {
    return system::FlasherServiceP4::getInstance().getHostInfo();
}

const std::vector<FlasherPinOption>& getAvailablePins() {
    return system::FlasherServiceP4::getInstance().getAvailablePins();
}

const std::vector<FlasherPreset>& getPresets() {
    return system::FlasherServiceP4::getInstance().getPresets();
}

FlasherConfig getDefaultConfig() {
    return system::FlasherServiceP4::getInstance().getDefaultConfig();
}

bool startFlash(const FlasherConfig& config, FlasherProgressCb progressCb) {
    return system::FlasherServiceP4::getInstance().startFlash(config, progressCb);
}

bool startFlash(FlasherProgressCb progressCb) {
    return system::FlasherServiceP4::getInstance().startFlash(progressCb);
}

} // namespace flasher
} // namespace cbdos

#endif // CBDOS_FEATURE_FLASHER
