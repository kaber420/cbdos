#include "cbdos/SystemMonitor.hpp"
#include <cstring>
#include <unordered_map>

#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#endif

namespace cbdos {

MemoryStats SystemMonitor::getMemoryStats() {
    MemoryStats stats;
#ifdef ESP_PLATFORM
    stats.internalFreeBytes = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    stats.internalLargestBlock = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
    stats.psramFreeBytes = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    stats.psramLargestBlock = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));
#endif
    return stats;
}

std::vector<TaskInfo> SystemMonitor::getTasks() {
    std::vector<TaskInfo> result;
#if defined(ESP_PLATFORM) && (configUSE_TRACE_FACILITY == 1)
    static std::unordered_map<UBaseType_t, uint32_t> s_prevTaskTime;
    static uint32_t s_prevTotalTime = 0;

    UBaseType_t taskCount = uxTaskGetNumberOfTasks();
    if (taskCount == 0) return result;

    std::vector<TaskStatus_t> statusArray(taskCount + 4);
    uint32_t totalRunTime = 0;
    UBaseType_t actualCount = uxTaskGetSystemState(statusArray.data(), statusArray.size(), &totalRunTime);

    const uint32_t deltaTotal = totalRunTime - s_prevTotalTime;
    const bool hasPrev = (s_prevTotalTime != 0) && (deltaTotal > 0);
    const uint32_t numCores = (configNUMBER_OF_CORES > 0) ? configNUMBER_OF_CORES : 1;

    std::unordered_map<UBaseType_t, uint32_t> nextTaskTime;
    nextTaskTime.reserve(actualCount);

    result.reserve(actualCount);
    for (UBaseType_t i = 0; i < actualCount; ++i) {
        const TaskStatus_t& ts = statusArray[i];
        TaskInfo info{};
        std::strncpy(info.name, ts.pcTaskName ? ts.pcTaskName : "?", sizeof(info.name) - 1);
        info.name[sizeof(info.name) - 1] = '\0';

#if (configNUMBER_OF_CORES > 1)
        BaseType_t core = xTaskGetCoreID(ts.xHandle);
        info.coreId = (core == tskNO_AFFINITY) ? 255 : static_cast<uint8_t>(core);
#else
        info.coreId = 0;
#endif
        info.priority = static_cast<uint8_t>(ts.uxCurrentPriority);
        info.state = static_cast<uint8_t>(ts.eCurrentState);
        info.stackFreeBytes = static_cast<uint32_t>(ts.usStackHighWaterMark * sizeof(StackType_t));

        if (hasPrev) {
            auto it = s_prevTaskTime.find(ts.xTaskNumber);
            if (it != s_prevTaskTime.end()) {
                uint32_t deltaTask = ts.ulRunTimeCounter - it->second;
                uint64_t denom = static_cast<uint64_t>(deltaTotal) * numCores;
                uint64_t pct = (static_cast<uint64_t>(deltaTask) * 100ULL) / denom;
                info.cpuPercent = static_cast<uint16_t>(pct > 100 ? 100 : pct);
            }
        }
        nextTaskTime[ts.xTaskNumber] = ts.ulRunTimeCounter;
        result.push_back(info);
    }

    s_prevTaskTime.swap(nextTaskTime);
    s_prevTotalTime = totalRunTime;
#endif
    return result;
}

const char* SystemMonitor::taskStateToString(uint8_t state) {
#ifdef ESP_PLATFORM
    switch (static_cast<eTaskState>(state)) {
        case eRunning:   return "RUN";
        case eReady:     return "RDY";
        case eBlocked:   return "BLK";
        case eSuspended: return "SUS";
        case eDeleted:   return "DEL";
        default:         return "?";
    }
#else
    (void)state;
    return "?";
#endif
}

} // namespace cbdos
