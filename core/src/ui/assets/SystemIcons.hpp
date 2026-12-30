#pragma once
#include <cstdint>
#include <string>
#include <lvgl.h>

namespace cbdos {
namespace ui {

class SystemIcons {
public:
    static void init();
    static void registerIcon(const std::string& appId, const uint8_t* argb8888Data, uint16_t w = 48, uint16_t h = 48);
    static const char* getSvgData(const std::string& appId);
    static lv_obj_t* createIcon(lv_obj_t* parent, const std::string& appId, int32_t size = 48);
};

} // namespace ui
} // namespace cbdos
