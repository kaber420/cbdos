#include "SystemIcons.hpp"
#include "cbdos/display.hpp"
#include <cstring>
#include <unordered_map>

namespace cbdos {
namespace ui {

static std::unordered_map<std::string, lv_image_dsc_t>& iconRegistry() {
    static std::unordered_map<std::string, lv_image_dsc_t> s_registry;
    return s_registry;
}

void SystemIcons::init() {
}

void SystemIcons::registerIcon(const std::string& appId, const uint8_t* argb8888Data, uint16_t w, uint16_t h) {
    if (appId.empty() || !argb8888Data || w == 0 || h == 0) return;
    lv_image_dsc_t dsc;
    lv_memzero(&dsc, sizeof(lv_image_dsc_t));
    dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    dsc.header.cf = LV_COLOR_FORMAT_ARGB8888;
    dsc.header.w = w;
    dsc.header.h = h;
    dsc.data_size = static_cast<uint32_t>(w) * static_cast<uint32_t>(h) * 4u;
    dsc.data = argb8888Data;
    iconRegistry()[appId] = dsc;
}

const char* SystemIcons::getSvgData(const std::string& appId) {
    (void)appId;
    return nullptr;
}

lv_obj_t* SystemIcons::createIcon(lv_obj_t* parent, const std::string& appId, int32_t size) {
    if (!parent) return nullptr;

    auto& reg = iconRegistry();
    auto it = reg.find(appId);
    if (it == reg.end()) return nullptr;

    const lv_image_dsc_t& dsc = it->second;
    lv_obj_t* bin_img = lv_image_create(parent);
    lv_image_set_src(bin_img, &dsc);
    if (size > 0 && dsc.header.w > 0 && size != static_cast<int32_t>(dsc.header.w)) {
        lv_image_set_scale(bin_img, (size * 256) / static_cast<int32_t>(dsc.header.w));
    }
    lv_obj_center(bin_img);
    lv_obj_remove_flag(bin_img, LV_OBJ_FLAG_CLICKABLE);
    return bin_img;
}

} // namespace ui
} // namespace cbdos
