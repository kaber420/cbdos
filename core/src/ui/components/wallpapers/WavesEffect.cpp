#include "WavesEffect.hpp"
#include <cmath>

namespace cbdos {
namespace ui {

void WavesEffect::init(int width, int height) {
    (void)width;
    (void)height;
}

void WavesEffect::update(int width, int height, bool isTouchPressed, const lv_point_t& touchPoint) {
    (void)width;
    (void)height;
    (void)isTouchPressed;
    (void)touchPoint;
}

bool WavesEffect::invalidateDirtyAreas(lv_obj_t* canvas) {
    if (!canvas) return false;
    int width = lv_obj_get_width(canvas);
    int height = lv_obj_get_height(canvas);
    if (width <= 0 || height <= 0) return false;

    int32_t y1 = std::min(static_cast<int32_t>(height * 0.45f) - 70,
                          static_cast<int32_t>(height * 0.60f) - 90);
    int32_t y2 = std::max(static_cast<int32_t>(height * 0.45f) + 70,
                          static_cast<int32_t>(height * 0.60f) + 90);

    wallpaperInvalidateArea(canvas, {0, y1, width - 1, y2});
    return true;
}

void WavesEffect::draw(lv_layer_t* layer, int width, int height, uint32_t tick) {
    const lv_area_t& clip = layer->_clip_area;
    float timeVal = tick * 0.03f;

    // Onda 1 (Cyan Neón)
    lv_draw_line_dsc_t line_dsc1;
    lv_draw_line_dsc_init(&line_dsc1);
    line_dsc1.color = lv_color_hex(0x00e5ff);
    line_dsc1.width = 2;
    line_dsc1.opa = LV_OPA_60;

    // Onda 2 (Violeta Neón)
    lv_draw_line_dsc_t line_dsc2;
    lv_draw_line_dsc_init(&line_dsc2);
    line_dsc2.color = lv_color_hex(0x9d4edd);
    line_dsc2.width = 3;
    line_dsc2.opa = LV_OPA_50;

    const int step = 24;
    for (int x = 0; x < width; x += step) {
        int nextX = x + step;
        if (nextX >= width) nextX = width - 1;
        if (nextX + 4 < clip.x1 || x - 4 > clip.x2) continue;

        float y1_curr = (height * 0.45f) + sinf(x * 0.015f + timeVal) * 45.0f + cosf(x * 0.008f - timeVal * 0.5f) * 20.0f;
        float y1_next = (height * 0.45f) + sinf(nextX * 0.015f + timeVal) * 45.0f + cosf(nextX * 0.008f - timeVal * 0.5f) * 20.0f;

        float y2_curr = (height * 0.60f) + cosf(x * 0.012f - timeVal * 0.8f) * 55.0f + sinf(x * 0.005f + timeVal * 0.4f) * 30.0f;
        float y2_next = (height * 0.60f) + cosf(nextX * 0.012f - timeVal * 0.8f) * 55.0f + sinf(nextX * 0.005f + timeVal * 0.4f) * 30.0f;

        line_dsc1.p1.x = x; line_dsc1.p1.y = (int32_t)y1_curr;
        line_dsc1.p2.x = nextX; line_dsc1.p2.y = (int32_t)y1_next;
        lv_draw_line(layer, &line_dsc1);

        line_dsc2.p1.x = x; line_dsc2.p1.y = (int32_t)y2_curr;
        line_dsc2.p2.x = nextX; line_dsc2.p2.y = (int32_t)y2_next;
        lv_draw_line(layer, &line_dsc2);
    }
}

} // namespace ui
} // namespace cbdos
