#pragma once

#include <cstdint>
#include <vector>

namespace cbdos {

struct TaskInfo {
    char name[16];
    uint8_t coreId;        ///< 0, 1 o 255 (sin afinidad)
    uint8_t priority;
    uint8_t state;         ///< eTaskState casteado a uint8_t
    uint16_t cpuPercent;   ///< Porcentaje estimado (0-100)
    uint32_t stackFreeBytes;
};

struct MemoryStats {
    uint32_t internalFreeBytes = 0;
    uint32_t internalLargestBlock = 0;
    uint32_t psramFreeBytes = 0;
    uint32_t psramLargestBlock = 0;
};

/**
 * @brief Monitor de solo lectura para tareas FreeRTOS y memoria (RAM interna / PSRAM).
 */
class SystemMonitor {
public:
    static MemoryStats getMemoryStats();
    static std::vector<TaskInfo> getTasks();
    static const char* taskStateToString(uint8_t state);
};

} // namespace cbdos
