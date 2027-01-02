#include "hal_usb_host_p4.hpp"
#include "hal_usb_hid_host_p4.hpp"
#include <esp_log.h>
#include <esp_timer.h>
#include <usb/usb_host.h>
#include <usb/cdc_acm_host.h>
#include <cstring>
#include <algorithm>

static const char* TAG = "HAL_USB_HOST_P4";

namespace cbdos {
namespace bsp {

namespace {

enum UsbEvtType {
    EVT_CONNECTED,
    EVT_DISCONNECTED
};

struct UsbEvtMsg {
    UsbEvtType type;
    uint16_t vid;
    uint16_t pid;
    uint8_t dev_class;
    uint8_t dev_addr;
    uint8_t hub_port;
    char manufacturer[32];
    char product[32];
    char serial[32];
};

static P4UsbHostBackend* s_backendInstance = nullptr;

static void usbStrDescToAscii(const usb_str_desc_t* desc, char* out, size_t outSize) {
    if (!out || outSize == 0) return;
    out[0] = '\0';
    if (!desc || desc->bLength <= 2) return;

    size_t numChars = (desc->bLength - 2) / 2;
    size_t idx = 0;
    for (size_t i = 0; i < numChars && idx + 1 < outSize; ++i) {
        uint16_t ch = desc->wData[i];
        out[idx++] = (ch >= 0x20 && ch <= 0x7E) ? static_cast<char>(ch) : '?';
    }
    out[idx] = '\0';
}

static void on_native_new_dev_cb(usb_device_handle_t usb_dev) {
    const usb_device_desc_t *desc = nullptr;
    if (usb_host_get_device_descriptor(usb_dev, &desc) != ESP_OK || !desc) {
        return;
    }

    if (desc->bDeviceClass == 0x09) {
        ESP_LOGI(TAG, "Hub USB detectado (VID:0x%04X PID:0x%04X), gestionado por ESP-IDF",
                 desc->idVendor, desc->idProduct);
        return;
    }

    usb_device_info_t dev_info = {};
    uint8_t dev_addr = 0;
    uint8_t hub_port = 0;
    char manufacturer[32] = {0};
    char product[32] = {0};
    char serial[32] = {0};

    if (usb_host_device_info(usb_dev, &dev_info) == ESP_OK) {
        dev_addr = dev_info.dev_addr;
        hub_port = dev_info.parent.port_num;
        usbStrDescToAscii(dev_info.str_desc_manufacturer, manufacturer, sizeof(manufacturer));
        usbStrDescToAscii(dev_info.str_desc_product, product, sizeof(product));
        usbStrDescToAscii(dev_info.str_desc_serial_num, serial, sizeof(serial));
    }

    ESP_LOGI(TAG, "🔌 Interrupción Hardware: Dispositivo detectado -> addr=%u, port=%u, VID=0x%04X, PID=0x%04X, Clase=0x%02X, Serial=%s",
             (unsigned)dev_addr, (unsigned)hub_port,
             desc->idVendor, desc->idProduct, desc->bDeviceClass,
             serial[0] ? serial : "(none)");

    if (s_backendInstance) {
        s_backendInstance->postEvent(true, desc->idVendor, desc->idProduct, desc->bDeviceClass,
                                     dev_addr, hub_port, manufacturer, product, serial);
    }
}

static void p4_usb_host_lib_task(void* arg) {
    auto* backend = static_cast<P4UsbHostBackend*>(arg);
    while (backend) {
        uint32_t event_flags = 0;
        esp_err_t err = usb_host_lib_handle_events(pdMS_TO_TICKS(10), &event_flags);
        if (err != ESP_OK && err != ESP_ERR_TIMEOUT) {
            ESP_LOGD(TAG, "usb_host_lib_handle_events: %s", esp_err_to_name(err));
        }
    }
    vTaskDelete(NULL);
}

static void p4_usb_mgr_task(void* arg) {
    auto* backend = static_cast<P4UsbHostBackend*>(arg);
    UsbEvtMsg msg;
    while (backend && backend->getEventQueue()) {
        if (xQueueReceive(backend->getEventQueue(), &msg, portMAX_DELAY) == pdTRUE) {
            if (msg.type == EVT_CONNECTED) {
                // Dar 50ms para permitir que el driver cdc_acm cierre el handle temporal
                vTaskDelay(pdMS_TO_TICKS(50));
                backend->handleDeviceConnected(msg.vid, msg.pid, msg.dev_class,
                                               msg.dev_addr, msg.hub_port,
                                               msg.manufacturer, msg.product, msg.serial);
            } else if (msg.type == EVT_DISCONNECTED) {
                backend->handleDeviceDisconnected(msg.dev_addr);
            }
        }
    }
    vTaskDelete(NULL);
}

} // anonymous namespace

static P4UsbHostBackend s_p4HostBackend;

P4UsbHostBackend* getP4UsbHostBackend() {
    return &s_p4HostBackend;
}

void initUsbHostBackendP4() {
    s_p4HostBackend.init();
}

P4UsbHostBackend::P4UsbHostBackend() {
    m_mutex = xSemaphoreCreateMutex();
    s_backendInstance = this;
}

P4UsbHostBackend::~P4UsbHostBackend() {
    deinit();
    if (m_mutex) {
        vSemaphoreDelete(m_mutex);
        m_mutex = nullptr;
    }
    s_backendInstance = nullptr;
}

P4UsbHostBackend::DeviceSlot* P4UsbHostBackend::findSlotByAddr(uint8_t devAddr) {
    if (devAddr == 0) return nullptr;
    for (auto& slot : m_slots) {
        if (slot.inUse && slot.info.devAddr == devAddr) {
            return &slot;
        }
    }
    return nullptr;
}

const P4UsbHostBackend::DeviceSlot* P4UsbHostBackend::findSlotByAddr(uint8_t devAddr) const {
    if (devAddr == 0) return nullptr;
    for (const auto& slot : m_slots) {
        if (slot.inUse && slot.info.devAddr == devAddr) {
            return &slot;
        }
    }
    return nullptr;
}

P4UsbHostBackend::DeviceSlot* P4UsbHostBackend::allocateSlot(uint8_t devAddr) {
    if (DeviceSlot* existing = findSlotByAddr(devAddr)) {
        return existing;
    }
    for (auto& slot : m_slots) {
        if (!slot.inUse) {
            return &slot;
        }
    }
    return nullptr;
}

void P4UsbHostBackend::reassignDefaultDeviceLocked() {
    if (m_defaultDevAddr != 0) {
        if (DeviceSlot* cur = findSlotByAddr(m_defaultDevAddr)) {
            if (cur->info.isConnected) return;
        }
    }
    m_defaultDevAddr = 0;
    for (const auto& slot : m_slots) {
        if (slot.inUse && slot.info.isConnected && slot.cdcChannel.isAttached()) {
            m_defaultDevAddr = slot.info.devAddr;
            return;
        }
    }
    for (const auto& slot : m_slots) {
        if (slot.inUse && slot.info.isConnected) {
            m_defaultDevAddr = slot.info.devAddr;
            return;
        }
    }
}

void P4UsbHostBackend::enterQuarantine(uint32_t durationMs, uint8_t devAddr) {
    if (!m_mutex || xSemaphoreTake(m_mutex, pdMS_TO_TICKS(500)) != pdTRUE) return;
    uint8_t targetAddr = (devAddr != 0) ? devAddr : m_defaultDevAddr;
    if (DeviceSlot* slot = findSlotByAddr(targetAddr)) {
        slot->quarantineUntilUs = esp_timer_get_time() + static_cast<int64_t>(durationMs) * 1000;
        ESP_LOGI(TAG, "Activando ventana de cuarentena USB para addr=%u (%u ms)",
                 (unsigned)targetAddr, durationMs);
    }
    xSemaphoreGive(m_mutex);
}

bool P4UsbHostBackend::isQuarantined(uint8_t devAddr) const {
    if (!m_mutex || xSemaphoreTake(m_mutex, pdMS_TO_TICKS(200)) != pdTRUE) return false;
    uint8_t targetAddr = (devAddr != 0) ? devAddr : m_defaultDevAddr;
    bool q = false;
    if (const DeviceSlot* slot = findSlotByAddr(targetAddr)) {
        q = (esp_timer_get_time() < slot->quarantineUntilUs);
    }
    xSemaphoreGive(m_mutex);
    return q;
}

bool P4UsbHostBackend::init() {
    if (m_initialized) return true;

    cbdos::usb::setUsbHostBackend(this);

    // 0. Crear cola de eventos y tarea gestora asíncrona para desacoplar el event loop USB
    if (!m_eventQueue) {
        m_eventQueue = xQueueCreate(16, sizeof(UsbEvtMsg));
    }
    if (!m_mgrTaskHdl) {
        xTaskCreatePinnedToCore(p4_usb_mgr_task, "usb_mgr_p4", 4096, this, 5, &m_mgrTaskHdl, 0);
    }

    // 1. Instalar la librería central de USB Host (única en todo el sistema)
    if (!m_hostInstalled) {
        usb_host_config_t host_config = {};
        host_config.skip_phy_setup = false;
        host_config.intr_flags = ESP_INTR_FLAG_LEVEL1;

        esp_err_t err = usb_host_install(&host_config);
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
            ESP_LOGE(TAG, "Error fatal instalando USB Host Library: %s", esp_err_to_name(err));
            return false;
        }
        m_hostInstalled = true;
        xTaskCreatePinnedToCore(p4_usb_host_lib_task, "usb_host_p4_lib", 4096, this, 5, &m_hostLibTaskHdl, 0);
    }

    // 2. Instalar el driver CDC-ACM Host unificado
    if (!m_cdcDriverInstalled) {
        cdc_acm_host_driver_config_t driver_config = {};
        driver_config.driver_task_stack_size = 4096;
        driver_config.driver_task_priority = 5;
        driver_config.xCoreID = 0;
        driver_config.new_dev_cb = on_native_new_dev_cb;
        esp_err_t err = cdc_acm_host_install(&driver_config);
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
            ESP_LOGE(TAG, "Error fatal instalando CDC-ACM Driver: %s", esp_err_to_name(err));
            return false;
        }
        m_cdcDriverInstalled = true;
    }

    // 3. Inicializar el driver HID Host para teclados físicos USB
    initUsbHidHostP4();

    m_initialized = true;
    ESP_LOGI(TAG, "HAL USB Host P4 inicializado con soporte multi-dispositivo (max=%u)",
             (unsigned)MAX_USB_DEVICES);
    return true;
}

void P4UsbHostBackend::deinit() {
    if (!m_initialized) return;
    if (xSemaphoreTake(m_mutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
        for (auto& slot : m_slots) {
            if (slot.inUse) {
                if (slot.activeDriver) {
                    slot.activeDriver->onDetach(slot.info);
                    slot.activeDriver = nullptr;
                }
                slot.inUse = false;
                slot.info = cbdos::usb::UsbDeviceInfo();
                slot.quarantineUntilUs = 0;
            }
        }
        m_defaultDevAddr = 0;
        xSemaphoreGive(m_mutex);
    }
    if (m_mgrTaskHdl) {
        vTaskDelete(m_mgrTaskHdl);
        m_mgrTaskHdl = nullptr;
    }
    if (m_eventQueue) {
        vQueueDelete(m_eventQueue);
        m_eventQueue = nullptr;
    }
    m_initialized = false;
}

bool P4UsbHostBackend::registerDriver(cbdos::usb::IUsbDriver* driver) {
    if (!driver) return false;
    if (xSemaphoreTake(m_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;

    for (auto* d : m_drivers) {
        if (d == driver) {
            xSemaphoreGive(m_mutex);
            return true;
        }
    }

    m_drivers.push_back(driver);
    std::sort(m_drivers.begin(), m_drivers.end(), [](cbdos::usb::IUsbDriver* a, cbdos::usb::IUsbDriver* b) {
        return a->getPriority() > b->getPriority();
    });

    ESP_LOGI(TAG, "Driver USB registrado en HAL: '%s' (prio=%u)", driver->getDriverName(), driver->getPriority());

    for (auto& slot : m_slots) {
        if (slot.inUse && slot.info.isConnected && !slot.activeDriver) {
            if (driver->match(slot.info) && driver->onAttach(slot.info)) {
                slot.activeDriver = driver;
            }
        }
    }

    xSemaphoreGive(m_mutex);
    return true;
}

bool P4UsbHostBackend::unregisterDriver(cbdos::usb::IUsbDriver* driver) {
    if (!driver) return false;
    if (xSemaphoreTake(m_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;

    for (auto& slot : m_slots) {
        if (slot.inUse && slot.activeDriver == driver) {
            driver->onDetach(slot.info);
            slot.activeDriver = nullptr;
        }
    }

    auto it = std::find(m_drivers.begin(), m_drivers.end(), driver);
    if (it != m_drivers.end()) {
        m_drivers.erase(it);
        xSemaphoreGive(m_mutex);
        return true;
    }

    xSemaphoreGive(m_mutex);
    return false;
}

bool P4UsbHostBackend::isDeviceConnected() const {
    if (!m_mutex || xSemaphoreTake(m_mutex, pdMS_TO_TICKS(200)) != pdTRUE) return false;
    bool connected = false;
    for (const auto& slot : m_slots) {
        if (slot.inUse && slot.info.isConnected) {
            connected = true;
            break;
        }
    }
    xSemaphoreGive(m_mutex);
    return connected;
}

bool P4UsbHostBackend::getActiveDevice(cbdos::usb::UsbDeviceInfo& outInfo) const {
    if (!m_mutex || xSemaphoreTake(m_mutex, pdMS_TO_TICKS(200)) != pdTRUE) {
        outInfo = cbdos::usb::UsbDeviceInfo();
        return false;
    }
    if (const DeviceSlot* slot = findSlotByAddr(m_defaultDevAddr)) {
        if (slot->info.isConnected) {
            outInfo = slot->info;
            xSemaphoreGive(m_mutex);
            return true;
        }
    }
    for (const auto& slot : m_slots) {
        if (slot.inUse && slot.info.isConnected) {
            outInfo = slot.info;
            xSemaphoreGive(m_mutex);
            return true;
        }
    }
    xSemaphoreGive(m_mutex);
    outInfo = cbdos::usb::UsbDeviceInfo();
    return false;
}

size_t P4UsbHostBackend::getConnectedDevices(std::vector<cbdos::usb::UsbDeviceInfo>& outDevices) const {
    outDevices.clear();
    if (!m_mutex || xSemaphoreTake(m_mutex, pdMS_TO_TICKS(200)) != pdTRUE) return 0;
    for (const auto& slot : m_slots) {
        if (slot.inUse && slot.info.isConnected) {
            outDevices.push_back(slot.info);
        }
    }
    xSemaphoreGive(m_mutex);
    return outDevices.size();
}

cbdos::usb::IUsbCdcChannel* P4UsbHostBackend::getCdcChannel(uint8_t devAddr) {
    if (!m_mutex || xSemaphoreTake(m_mutex, pdMS_TO_TICKS(200)) != pdTRUE) return nullptr;
    uint8_t targetAddr = (devAddr != 0) ? devAddr : m_defaultDevAddr;
    cbdos::usb::IUsbCdcChannel* ch = nullptr;
    if (DeviceSlot* slot = findSlotByAddr(targetAddr)) {
        if (slot->info.isConnected) {
            ch = &slot->cdcChannel;
        }
    }
    xSemaphoreGive(m_mutex);
    return ch;
}

cbdos::usb::IUsbCdcChannel* P4UsbHostBackend::getCdcChannel() {
    return getCdcChannel(0);
}

bool P4UsbHostBackend::setDefaultDevice(uint8_t devAddr) {
    if (!m_mutex || xSemaphoreTake(m_mutex, pdMS_TO_TICKS(200)) != pdTRUE) return false;
    bool ok = false;
    if (DeviceSlot* slot = findSlotByAddr(devAddr)) {
        if (slot->info.isConnected) {
            m_defaultDevAddr = devAddr;
            ok = true;
            ESP_LOGI(TAG, "Dispositivo USB por defecto cambiado a addr=%u (%s)",
                     (unsigned)devAddr, slot->info.product);
        }
    }
    xSemaphoreGive(m_mutex);
    return ok;
}

uint8_t P4UsbHostBackend::getDefaultDeviceAddr() const {
    if (!m_mutex || xSemaphoreTake(m_mutex, pdMS_TO_TICKS(200)) != pdTRUE) return 0;
    uint8_t addr = m_defaultDevAddr;
    xSemaphoreGive(m_mutex);
    return addr;
}

void P4UsbHostBackend::registerEventCallback(cbdos::usb::UsbEventCallback callback) {
    m_eventCb = callback;
}

void P4UsbHostBackend::handleDeviceConnected(uint16_t vid, uint16_t pid, uint8_t dev_class,
                                             uint8_t dev_addr, uint8_t hub_port,
                                             const char* manufacturer, const char* product, const char* serial) {
    if (xSemaphoreTake(m_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return;

    DeviceSlot* slot = allocateSlot(dev_addr);
    if (!slot) {
        ESP_LOGE(TAG, "Pool de dispositivos USB lleno (max=%u), ignorando addr=%u",
                 (unsigned)MAX_USB_DEVICES, (unsigned)dev_addr);
        xSemaphoreGive(m_mutex);
        return;
    }

    bool wasQuarantined = (esp_timer_get_time() < slot->quarantineUntilUs);
    if (slot->inUse && slot->activeDriver) {
        slot->activeDriver->onDetach(slot->info);
        slot->activeDriver = nullptr;
    }

    slot->inUse = true;
    slot->info = cbdos::usb::UsbDeviceInfo();
    slot->info.vid = vid;
    slot->info.pid = pid;
    slot->info.devAddr = dev_addr;
    slot->info.hubPort = hub_port;
    slot->info.isConnected = true;
    slot->info.role = cbdos::usb::DeviceRole::Unassigned;

    if (serial && serial[0]) {
        strncpy(slot->info.serialNumber, serial, sizeof(slot->info.serialNumber) - 1);
    }

    bool isKnownSerial = false;
    if (vid == 0x303A) {
        strncpy(slot->info.manufacturer, (manufacturer && manufacturer[0]) ? manufacturer : "Espressif Systems",
                sizeof(slot->info.manufacturer) - 1);
        if (product && product[0]) {
            strncpy(slot->info.product, product, sizeof(slot->info.product) - 1);
        } else if (pid == 0x1001) {
            strncpy(slot->info.product, "ESP32 USB-Serial-JTAG", sizeof(slot->info.product) - 1);
        } else if (pid == 0x0002) {
            strncpy(slot->info.product, "ESP32-S2 USB CDC", sizeof(slot->info.product) - 1);
        } else {
            strncpy(slot->info.product, "Dispositivo Espressif", sizeof(slot->info.product) - 1);
        }
        isKnownSerial = true;
    } else if (vid == 0x10C4) {
        strncpy(slot->info.manufacturer, (manufacturer && manufacturer[0]) ? manufacturer : "Silicon Labs",
                sizeof(slot->info.manufacturer) - 1);
        strncpy(slot->info.product, (product && product[0]) ? product : "CP210x UART Bridge",
                sizeof(slot->info.product) - 1);
        isKnownSerial = true;
    } else if (vid == 0x1A86) {
        strncpy(slot->info.manufacturer, (manufacturer && manufacturer[0]) ? manufacturer : "Winchiphead",
                sizeof(slot->info.manufacturer) - 1);
        strncpy(slot->info.product, (product && product[0]) ? product : "CH340 Serial Converter",
                sizeof(slot->info.product) - 1);
        isKnownSerial = true;
    } else if (vid == 0x0403) {
        strncpy(slot->info.manufacturer, (manufacturer && manufacturer[0]) ? manufacturer : "FTDI",
                sizeof(slot->info.manufacturer) - 1);
        strncpy(slot->info.product, (product && product[0]) ? product : "FT232 / FTDI Serial",
                sizeof(slot->info.product) - 1);
        isKnownSerial = true;
    } else {
        strncpy(slot->info.manufacturer, (manufacturer && manufacturer[0]) ? manufacturer : "Desconocido",
                sizeof(slot->info.manufacturer) - 1);
        if (product && product[0]) {
            strncpy(slot->info.product, product, sizeof(slot->info.product) - 1);
        } else {
            snprintf(slot->info.product, sizeof(slot->info.product), "USB %04X:%04X", vid, pid);
        }
    }

    if (dev_class == 0x02 || isKnownSerial) {
        slot->info.devClass = cbdos::usb::DeviceClass::CdcAcm;
    } else if (dev_class == 0xFF) {
        slot->info.devClass = cbdos::usb::DeviceClass::VendorSpecific;
    } else if (dev_class == 0x08) {
        slot->info.devClass = cbdos::usb::DeviceClass::MassStorage;
    } else if (dev_class == 0x03) {
        slot->info.devClass = cbdos::usb::DeviceClass::Hid;
    } else {
        slot->info.devClass = cbdos::usb::DeviceClass::Unknown;
    }

    ESP_LOGI(TAG, "Dispositivo Conectado [addr=%u, port=%u]: %s %s (VID:0x%04X, PID:0x%04X, Serial:%s, Cuarentena=%s)",
             (unsigned)dev_addr, (unsigned)hub_port,
             slot->info.manufacturer, slot->info.product, vid, pid,
             slot->info.serialNumber[0] ? slot->info.serialNumber : "-",
             wasQuarantined ? "SI" : "NO");

    for (auto* driver : m_drivers) {
        if (driver->match(slot->info)) {
            ESP_LOGI(TAG, "Asignando driver '%s' a dispositivo addr=%u",
                     driver->getDriverName(), (unsigned)dev_addr);
            if (driver->onAttach(slot->info)) {
                slot->activeDriver = driver;
                break;
            }
        }
    }

    if (!slot->activeDriver && slot->cdcChannel.match(slot->info)) {
        ESP_LOGI(TAG, "Asignando canal CDC del slot a dispositivo addr=%u", (unsigned)dev_addr);
        if (slot->cdcChannel.onAttach(slot->info)) {
            slot->activeDriver = &slot->cdcChannel;
        }
    }

    reassignDefaultDeviceLocked();

    cbdos::usb::UsbDeviceInfo infoCopy = slot->info;
    cbdos::usb::UsbEventCause cause = wasQuarantined ?
        cbdos::usb::UsbEventCause::TargetResetInduced :
        cbdos::usb::UsbEventCause::PhysicalHotPlug;
    auto cb = m_eventCb;

    xSemaphoreGive(m_mutex);

    if (cb) {
        cb(infoCopy, true, cause);
    }
}

void P4UsbHostBackend::handleDeviceDisconnected(uint8_t dev_addr) {
    if (xSemaphoreTake(m_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return;

    uint8_t targetAddr = (dev_addr != 0) ? dev_addr : m_defaultDevAddr;
    DeviceSlot* slot = findSlotByAddr(targetAddr);
    if (!slot || !slot->info.isConnected) {
        xSemaphoreGive(m_mutex);
        return;
    }

    if (esp_timer_get_time() < slot->quarantineUntilUs) {
        ESP_LOGW(TAG, "Desconexión detectada bajo cuarentena en addr=%u: ignorando falso disconnect para mantener sesión",
                 (unsigned)targetAddr);
        xSemaphoreGive(m_mutex);
        return;
    }

    ESP_LOGW(TAG, "Dispositivo USB desconectado físicamente (addr=%u, VID:0x%04X PID:0x%04X)",
             (unsigned)targetAddr, slot->info.vid, slot->info.pid);

    cbdos::usb::UsbDeviceInfo infoCopy = slot->info;
    if (slot->activeDriver) {
        slot->activeDriver->onDetach(slot->info);
        slot->activeDriver = nullptr;
    }

    slot->inUse = false;
    slot->info = cbdos::usb::UsbDeviceInfo();
    slot->quarantineUntilUs = 0;

    if (m_defaultDevAddr == targetAddr) {
        m_defaultDevAddr = 0;
        reassignDefaultDeviceLocked();
    }

    auto cb = m_eventCb;
    xSemaphoreGive(m_mutex);

    if (cb) {
        cb(infoCopy, false, cbdos::usb::UsbEventCause::PhysicalHotPlug);
    }
}

void P4UsbHostBackend::postEvent(bool connected, uint16_t vid, uint16_t pid, uint8_t dev_class,
                                 uint8_t dev_addr, uint8_t hub_port,
                                 const char* manufacturer, const char* product, const char* serial) {
    if (!m_eventQueue) return;
    UsbEvtMsg msg = {};
    msg.type = connected ? EVT_CONNECTED : EVT_DISCONNECTED;
    msg.vid = vid;
    msg.pid = pid;
    msg.dev_class = dev_class;
    msg.dev_addr = dev_addr;
    msg.hub_port = hub_port;
    if (manufacturer) strncpy(msg.manufacturer, manufacturer, sizeof(msg.manufacturer) - 1);
    if (product) strncpy(msg.product, product, sizeof(msg.product) - 1);
    if (serial) strncpy(msg.serial, serial, sizeof(msg.serial) - 1);
    xQueueSend(m_eventQueue, &msg, 0);
}

} // namespace bsp
} // namespace cbdos
