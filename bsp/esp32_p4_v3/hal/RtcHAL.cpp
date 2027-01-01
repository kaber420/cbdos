#include "RtcHAL.hpp"
#include "cbdos_device_tree.h"
#include <esp_log.h>
#include <cstring>

namespace cbdos {
namespace bsp {

static const char* TAG = "RtcHAL";

// Registros Epson RX8025T (hora en UTC)
static constexpr uint8_t REG_SEC = 0x00;
static constexpr uint8_t REG_FLAG = 0x0E;
static constexpr uint8_t FLAG_VLF = 0x02; // Oscillator stopped / low voltage: hora invalida
static constexpr int I2C_TIMEOUT_MS = 100;

static constexpr int64_t VALID_EPOCH = 1704067200LL; // 2024-01-01 00:00:00 UTC
static constexpr int64_t LAST_EPOCH = 4102444800LL;  // 2100-01-01 00:00:00 UTC

static inline uint8_t bcd2dec(uint8_t b) {
    return static_cast<uint8_t>((b >> 4) * 10 + (b & 0x0F));
}

static inline uint8_t dec2bcd(int d) {
    return static_cast<uint8_t>(((d / 10) << 4) | (d % 10));
}

// UTC struct tm -> epoch seconds (newlib no provee timegm)
static int64_t utcToEpoch(const struct tm* t) {
    int y = t->tm_year + 1900;
    int m = t->tm_mon + 1;
    int d = t->tm_mday;
    y -= (m <= 2) ? 1 : 0;
    int era = (y >= 0 ? y : y - 399) / 400;
    int yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t days = static_cast<int64_t>(era) * 146097LL + doe - 719468LL;
    return days * 86400LL + t->tm_hour * 3600LL + t->tm_min * 60LL + t->tm_sec;
}

bool RtcHAL::readRegs(uint8_t reg, uint8_t* buf, size_t len) {
    if (!m_dev || !buf || len == 0) return false;
    return i2c_master_transmit_receive(m_dev, &reg, 1, buf, len, I2C_TIMEOUT_MS) == ESP_OK;
}

bool RtcHAL::writeBytes(const uint8_t* buf, size_t len) {
    if (!m_dev || !buf || len == 0) return false;
    return i2c_master_transmit(m_dev, buf, len, I2C_TIMEOUT_MS) == ESP_OK;
}

bool RtcHAL::init(i2c_master_bus_handle_t bus) {
    if constexpr (!cbdos::board::rtc::SUPPORTED) {
        return false;
    }

    if (m_available) return true;
    if (!bus) {
        ESP_LOGW(TAG, "Bus I2C nulo; no se puede inicializar RTC");
        return false;
    }

    if (!m_mutex) {
        m_mutex = xSemaphoreCreateMutex();
        if (!m_mutex) {
            ESP_LOGE(TAG, "Fallo al crear mutex para RtcHAL");
            return false;
        }
    }

    xSemaphoreTake(m_mutex, portMAX_DELAY);

    i2c_device_config_t cfg = {};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address = cbdos::board::rtc::I2C_ADDR;
    cfg.scl_speed_hz = cbdos::board::rtc::I2C_FREQ;

    esp_err_t err = i2c_master_bus_add_device(bus, &cfg, &m_dev);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "No se pudo registrar dispositivo RTC 0x%02X: %s",
                 cbdos::board::rtc::I2C_ADDR, esp_err_to_name(err));
        m_dev = nullptr;
        xSemaphoreGive(m_mutex);
        return false;
    }

    uint8_t flag = 0;
    if (!readRegs(REG_FLAG, &flag, 1)) {
        ESP_LOGW(TAG, "RTC %s (0x%02X) no responde en I2C%d",
                 cbdos::board::rtc::DRIVER,
                 cbdos::board::rtc::I2C_ADDR,
                 cbdos::board::rtc::I2C_PORT);
        i2c_master_bus_rm_device(m_dev);
        m_dev = nullptr;
        m_available = false;
        xSemaphoreGive(m_mutex);
        return false;
    }

    m_available = true;
    ESP_LOGI(TAG, "RTC %s detectado en 0x%02X (I2C%d, FLAG=0x%02X, VLF=%d)",
             cbdos::board::rtc::DRIVER,
             cbdos::board::rtc::I2C_ADDR,
             cbdos::board::rtc::I2C_PORT,
             flag,
             (flag & FLAG_VLF) ? 1 : 0);

    xSemaphoreGive(m_mutex);
    return true;
}

bool RtcHAL::readEpoch(time_t& outEpoch) {
    if (!m_available || !m_dev || !m_mutex) return false;

    xSemaphoreTake(m_mutex, portMAX_DELAY);

    uint8_t flag = 0;
    uint8_t r[7] = {};
    bool ok = readRegs(REG_FLAG, &flag, 1) && readRegs(REG_SEC, r, sizeof(r));

    xSemaphoreGive(m_mutex);

    if (!ok) {
        ESP_LOGW(TAG, "Error leyendo registros RX8025T");
        return false;
    }

    if (flag & FLAG_VLF) {
        ESP_LOGW(TAG, "RTC con bit VLF activo (oscilador detenido / pila vacia o ausente)");
        return false;
    }

    struct tm t = {};
    t.tm_sec = bcd2dec(r[0] & 0x7F);
    t.tm_min = bcd2dec(r[1] & 0x7F);
    t.tm_hour = bcd2dec(r[2] & 0x3F);
    // r[3] es mascara de dia de la semana (1 << tm_wday) en RX8025T
    t.tm_mday = bcd2dec(r[4] & 0x3F);
    t.tm_mon = bcd2dec(r[5] & 0x1F) - 1;
    t.tm_year = bcd2dec(r[6]) + 100;

    bool sane = (t.tm_mon >= 0 && t.tm_mon < 12 &&
                 t.tm_mday >= 1 && t.tm_mday <= 31 &&
                 t.tm_hour < 24 && t.tm_min < 60 && t.tm_sec < 60);
    if (!sane) {
        ESP_LOGW(TAG, "Fecha/hora RTC fuera de rango");
        return false;
    }

    int64_t epoch = utcToEpoch(&t);
    if (epoch < VALID_EPOCH || epoch >= LAST_EPOCH) {
        ESP_LOGW(TAG, "Epoch RTC fuera de rango valido (%lld)", (long long)epoch);
        return false;
    }

    outEpoch = static_cast<time_t>(epoch);
    return true;
}

bool RtcHAL::writeEpoch(time_t epoch) {
    if (!m_available || !m_dev || !m_mutex) return false;

    int64_t ep = static_cast<int64_t>(epoch);
    if (ep < VALID_EPOCH || ep >= LAST_EPOCH) {
        ESP_LOGW(TAG, "Epoch invalido para escribir en RTC: %lld", (long long)ep);
        return false;
    }

    struct tm t = {};
    if (!gmtime_r(&epoch, &t)) {
        return false;
    }

    uint8_t buf[8] = {
        REG_SEC,
        dec2bcd(t.tm_sec),
        dec2bcd(t.tm_min),
        dec2bcd(t.tm_hour),
        static_cast<uint8_t>(1U << t.tm_wday),
        dec2bcd(t.tm_mday),
        dec2bcd(t.tm_mon + 1),
        dec2bcd(t.tm_year - 100)
    };
    uint8_t clearFlag[2] = { REG_FLAG, 0x00 };

    xSemaphoreTake(m_mutex, portMAX_DELAY);
    bool ok = writeBytes(buf, sizeof(buf)) && writeBytes(clearFlag, sizeof(clearFlag));
    xSemaphoreGive(m_mutex);

    if (!ok) {
        ESP_LOGW(TAG, "Error escribiendo registros RX8025T");
        return false;
    }

    return true;
}

} // namespace bsp
} // namespace cbdos
