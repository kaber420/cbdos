#include "cbdos/hid.hpp"
#include "cbdos/system.hpp"
#include "KerberosManager.hpp"
#include <esp_log.h>
#include <tinyusb.h>
#include <class/hid/hid_device.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <cstring>

static const char* TAG = "HAL_HID_P4";

namespace {

// Interfaces HID independientes dentro de un mismo dispositivo USB compuesto (cero CDC):
//   Interfaz 0: Teclado + Ratón / Deck (Report ID 1 y 2, EP 0x81 IN)
//   Interfaz 1: FIDO2 / CTAPHID puro (64B IN/OUT sin Report ID, EP 0x02 OUT / 0x82 IN)
#define ITF_NUM_KB_MOUSE   0
#define ITF_NUM_FIDO       1

#define REPORT_ID_KEYBOARD 1
#define REPORT_ID_MOUSE    2

#define EPNUM_HID_KB_IN    0x81
#define EPNUM_HID_FIDO_OUT 0x02
#define EPNUM_HID_FIDO_IN  0x82

const uint8_t hid_report_descriptor[] = {
    TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(REPORT_ID_KEYBOARD)),
    TUD_HID_REPORT_DESC_MOUSE(HID_REPORT_ID(REPORT_ID_MOUSE))
};

// Descriptor oficial FIDO Alliance (Usage Page 0xF1D0, CTAPHID) sin Report ID: 64B IN / 64B OUT
const uint8_t fido_report_descriptor[] = {
    0x06, 0xD0, 0xF1, // Usage Page (FIDO Alliance 0xF1D0)
    0x09, 0x01,       // Usage (CTAPHID)
    0xA1, 0x01,       // Collection (Application)
    0x09, 0x20,       //   Usage (Input Report Data)
    0x15, 0x00,       //   Logical Min 0
    0x26, 0xFF, 0x00, //   Logical Max 255
    0x75, 0x08,       //   Report Size 8
    0x95, 0x40,       //   Report Count 64 (0x40)
    0x81, 0x02,       //   Input (Data,Var,Abs)
    0x09, 0x21,       //   Usage (Output Report Data)
    0x15, 0x00,       //   Logical Min 0
    0x26, 0xFF, 0x00, //   Logical Max 255
    0x75, 0x08,       //   Report Size 8
    0x95, 0x40,       //   Report Count 64 (0x40)
    0x91, 0x02,       //   Output (Data,Var,Abs)
    0xC0              // End Collection
};

#define TUD_HID_CONFIG_DESC_LEN (TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN + TUD_HID_INOUT_DESC_LEN)

static const uint8_t hid_configuration_descriptor[] = {
    // Config number, interface count, string index, total length, attribute, power in mA
    TUD_CONFIG_DESCRIPTOR(1, 2, 0, TUD_HID_CONFIG_DESC_LEN, 0, 100),
    // Interfaz 0: Keyboard + Mouse (Report ID 1 y 2)
    TUD_HID_DESCRIPTOR(ITF_NUM_KB_MOUSE, 0, HID_ITF_PROTOCOL_NONE, sizeof(hid_report_descriptor), EPNUM_HID_KB_IN, CFG_TUD_HID_EP_BUFSIZE, 5),
    // Interfaz 1: FIDO2 / CTAPHID puro (64B IN/OUT sin Report ID)
    TUD_HID_INOUT_DESCRIPTOR(ITF_NUM_FIDO, 0, HID_ITF_PROTOCOL_NONE, sizeof(fido_report_descriptor), EPNUM_HID_FIDO_OUT, EPNUM_HID_FIDO_IN, 64, 5)
};

static QueueHandle_t s_fidoQueue = nullptr;
static TaskHandle_t s_fidoTask = nullptr;

static void fidoWorkerTask(void*) {
    uint8_t pkt[64];
    for (;;) {
        if (xQueueReceive(s_fidoQueue, pkt, portMAX_DELAY) == pdTRUE) {
            cbdos::security::KerberosManager::instance().handleIncomingUsbReport(pkt);
        }
    }
}

class Esp32P4HidDriver : public cbdos::hid::IHidDriver {
public:
    Esp32P4HidDriver() : m_ledState(0), m_enabled(false) {}

    bool init() {
        m_enabled = false;
        ESP_LOGI(TAG, "Driver USB HID registrado (inactivo por defecto)");
        return true;
    }

    bool enable() override {
        if (m_enabled) return true;

        ESP_LOGI(TAG, "Activando stack TinyUSB Device HID compuesto (KB/Mouse + FIDO2)...");

        if (!s_fidoQueue) {
            s_fidoQueue = xQueueCreate(16, 64);
        }
        if (s_fidoQueue && !s_fidoTask) {
            xTaskCreate(fidoWorkerTask, "fido_hid_worker", 8192, nullptr, 4, &s_fidoTask);
        }

        cbdos::security::KerberosManager::instance().init();
        cbdos::security::KerberosManager::instance().setUsbSendCallback([this](const uint8_t packet[64]) {
            sendFidoReport(packet);
        });

        const tinyusb_config_t tusb_cfg = {
            .device_descriptor = NULL,
            .string_descriptor = NULL,
            .string_descriptor_count = 0,
            .external_phy = false,
#if (TUD_OPT_HIGH_SPEED)
            .fs_configuration_descriptor = hid_configuration_descriptor,
            .hs_configuration_descriptor = hid_configuration_descriptor,
            .qualifier_descriptor = NULL,
#else
            .configuration_descriptor = hid_configuration_descriptor,
#endif
            .self_powered = false,
            .vbus_monitor_io = 0
        };

        esp_err_t ret = tinyusb_driver_install(&tusb_cfg);
        if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
            ESP_LOGE(TAG, "tinyusb_driver_install fallo con error: %s", esp_err_to_name(ret));
            return false;
        }

        ESP_LOGI(TAG, "tinyusb_driver_install OK. Habilitando conexión D+/D- (tud_connect)...");
        tud_connect();

        m_enabled = true;
        return true;
    }

    bool disable() override {
        if (!m_enabled) return true;

        ESP_LOGI(TAG, "Desconectando y desactivando stack TinyUSB Device HID...");
        tud_disconnect();
        tinyusb_driver_uninstall();

        m_enabled = false;
        return true;
    }

    bool isEnabled() const override {
        return m_enabled;
    }

    bool isConnected() override {
        return m_enabled && (tud_mounted() || tud_connected());
    }

    bool isReady() override {
        return m_enabled && tud_hid_n_ready(ITF_NUM_KB_MOUSE);
    }

    bool sendFidoReport(const uint8_t packet[64]) {
        for (int i = 0; i < 200; i++) {
            if (!m_enabled) return false;
            if (tud_hid_n_ready(ITF_NUM_FIDO) && tud_hid_n_report(ITF_NUM_FIDO, 0, packet, 64)) {
                return true;
            }
            vTaskDelay(pdMS_TO_TICKS(1));
        }
        return false;
    }

    void sendReport(uint8_t modifiers, const uint8_t keycodes[6]) override {
        if (!m_enabled) return;
        if (!tud_hid_n_ready(ITF_NUM_KB_MOUSE)) {
            cbdos::system::sleepMs(5);
            if (!tud_hid_n_ready(ITF_NUM_KB_MOUSE)) return;
        }

        hid_keyboard_report_t report;
        report.modifier = modifiers;
        report.reserved = 0;
        memcpy(report.keycode, keycodes, 6);

        tud_hid_n_report(ITF_NUM_KB_MOUSE, REPORT_ID_KEYBOARD, &report, sizeof(report));
    }

    void sendMouseReport(uint8_t buttons, int8_t x, int8_t y, int8_t wheel) override {
        if (!m_enabled) return;
        if (!tud_hid_n_ready(ITF_NUM_KB_MOUSE)) {
            cbdos::system::sleepMs(5);
            if (!tud_hid_n_ready(ITF_NUM_KB_MOUSE)) return;
        }

        hid_mouse_report_t report;
        report.buttons = buttons;
        report.x = x;
        report.y = y;
        report.wheel = wheel;
        report.pan = 0;

        tud_hid_n_report(ITF_NUM_KB_MOUSE, REPORT_ID_MOUSE, &report, sizeof(report));
    }

    uint8_t getHostLedState() override {
        return m_ledState;
    }

    void updateLedState(uint8_t state) {
        m_ledState = state;
        cbdos::hid::onHostLedStateChanged(state);
    }

private:
    uint8_t m_ledState;
    bool m_enabled;
};

static Esp32P4HidDriver s_p4HidDriver;

} // namespace

// Invocado por TinyUSB cuando el Host envía un SET_REPORT o paquete Interrupt OUT
extern "C" void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                                      hid_report_type_t report_type,
                                      uint8_t const* buffer, uint16_t bufsize) {
    if (instance == ITF_NUM_KB_MOUSE) {
        if (report_type == HID_REPORT_TYPE_OUTPUT && report_id == REPORT_ID_KEYBOARD && bufsize >= 1) {
            uint8_t led_status = buffer[0];
            s_p4HidDriver.updateLedState(led_status);
            ESP_LOGD(TAG, "Host LED SET_REPORT: 0x%02X (Num:%d Caps:%d Scroll:%d)",
                     led_status,
                     (led_status & cbdos::hid::LED_NUMLOCK) ? 1 : 0,
                     (led_status & cbdos::hid::LED_CAPSLOCK) ? 1 : 0,
                     (led_status & cbdos::hid::LED_SCROLLLOCK) ? 1 : 0);
        }
    } else if (instance == ITF_NUM_FIDO) {
        // En transferencias Interrupt OUT, TinyUSB entrega report_type == 0
        if (s_fidoQueue && buffer && bufsize >= 64) {
            xQueueSend(s_fidoQueue, buffer, 0);
        }
    }
}

// Invocado por TinyUSB para obtener el descriptor de reporte de cada interfaz
extern "C" uint8_t const * tud_hid_descriptor_report_cb(uint8_t instance) {
    if (instance == ITF_NUM_FIDO) {
        return fido_report_descriptor;
    }
    return hid_report_descriptor;
}

// Invocado por TinyUSB cuando el host pide GET_REPORT
extern "C" uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id,
                                         hid_report_type_t report_type,
                                         uint8_t* buffer, uint16_t reqlen) {
    (void)instance;
    (void)report_id;
    (void)report_type;
    (void)buffer;
    (void)reqlen;
    return 0;
}

namespace cbdos {
namespace bsp {

void initHidDriverP4() {
    s_p4HidDriver.init();
    ::cbdos::hid::registerDriver(&s_p4HidDriver);
    ESP_LOGI(TAG, "Driver USB HID para ESP32-P4 registrado y activo en cbdos::hid");
}

} // namespace bsp
} // namespace cbdos

