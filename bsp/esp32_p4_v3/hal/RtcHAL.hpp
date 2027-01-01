#pragma once

#include <ctime>
#include <driver/i2c_master.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace cbdos {
namespace bsp {

class RtcHAL {
public:
    static RtcHAL& getInstance() {
        static RtcHAL instance;
        return instance;
    }

    bool init(i2c_master_bus_handle_t bus);
    bool isAvailable() const { return m_available; }
    bool readEpoch(time_t& outEpoch);
    bool writeEpoch(time_t epoch);

private:
    RtcHAL() = default;
    ~RtcHAL() = default;
    RtcHAL(const RtcHAL&) = delete;
    RtcHAL& operator=(const RtcHAL&) = delete;

    bool readRegs(uint8_t reg, uint8_t* buf, size_t len);
    bool writeBytes(const uint8_t* buf, size_t len);

    i2c_master_dev_handle_t m_dev = nullptr;
    SemaphoreHandle_t m_mutex = nullptr;
    bool m_available = false;
};

} // namespace bsp
} // namespace cbdos
