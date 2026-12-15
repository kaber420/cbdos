#pragma once

#include "cbdos/usb_host.hpp"
#include "hal_usb_cdc_p4.hpp"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <array>
#include <vector>

namespace cbdos {
namespace bsp {

class P4UsbHostBackend : public cbdos::usb::IUsbHostBackend {
public:
    static constexpr size_t MAX_USB_DEVICES = 8;

    P4UsbHostBackend();
    ~P4UsbHostBackend() override;

    bool init() override;
    void deinit() override;
    bool supportsHost() const override { return true; }

    bool registerDriver(cbdos::usb::IUsbDriver* driver) override;
    bool unregisterDriver(cbdos::usb::IUsbDriver* driver) override;

    bool isDeviceConnected() const override;
    bool getActiveDevice(cbdos::usb::UsbDeviceInfo& outInfo) const override;

    size_t getConnectedDevices(std::vector<cbdos::usb::UsbDeviceInfo>& outDevices) const override;
    cbdos::usb::IUsbCdcChannel* getCdcChannel(uint8_t devAddr) override;
    bool setDefaultDevice(uint8_t devAddr) override;
    uint8_t getDefaultDeviceAddr() const override;

    void registerEventCallback(cbdos::usb::UsbEventCallback callback) override;
    cbdos::usb::IUsbCdcChannel* getCdcChannel() override;

    // Métodos internos invocados por las tareas FreeRTOS
    void handleDeviceConnected(uint16_t vid, uint16_t pid, uint8_t dev_class,
                               uint8_t dev_addr, uint8_t hub_port,
                               const char* manufacturer, const char* product, const char* serial);
    void handleDeviceDisconnected(uint8_t dev_addr = 0);

    // Ventana de cuarentena por dispositivo para evitar desconexiones falsas durante reset de targets nativos
    void enterQuarantine(uint32_t durationMs = 1500, uint8_t devAddr = 0);
    bool isQuarantined(uint8_t devAddr = 0) const;

    // Enviar evento a la cola del backend y obtener handle de cola
    void postEvent(bool connected, uint16_t vid = 0, uint16_t pid = 0, uint8_t dev_class = 0,
                   uint8_t dev_addr = 0, uint8_t hub_port = 0,
                   const char* manufacturer = nullptr, const char* product = nullptr, const char* serial = nullptr);
    QueueHandle_t getEventQueue() const { return m_eventQueue; }

private:
    struct DeviceSlot {
        cbdos::usb::UsbDeviceInfo info;
        P4UsbCdcChannel cdcChannel;
        cbdos::usb::IUsbDriver* activeDriver = nullptr;
        int64_t quarantineUntilUs = 0;
        bool inUse = false;
    };

    DeviceSlot* findSlotByAddr(uint8_t devAddr);
    const DeviceSlot* findSlotByAddr(uint8_t devAddr) const;
    DeviceSlot* allocateSlot(uint8_t devAddr);
    void reassignDefaultDeviceLocked();

    mutable SemaphoreHandle_t m_mutex = nullptr;
    bool m_initialized = false;
    bool m_hostInstalled = false;
    bool m_cdcDriverInstalled = false;

    TaskHandle_t m_hostLibTaskHdl = nullptr;
    TaskHandle_t m_mgrTaskHdl = nullptr;
    QueueHandle_t m_eventQueue = nullptr;

    std::array<DeviceSlot, MAX_USB_DEVICES> m_slots;
    uint8_t m_defaultDevAddr = 0;
    std::vector<cbdos::usb::IUsbDriver*> m_drivers;
    cbdos::usb::UsbEventCallback m_eventCb = nullptr;
};

void initUsbHostBackendP4();
P4UsbHostBackend* getP4UsbHostBackend();

} // namespace bsp
} // namespace cbdos
