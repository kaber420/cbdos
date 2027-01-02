#include "Synthwave80sEffect.hpp"
#include <cmath>

namespace cbdos {
namespace ui {

void Synthwave80sEffect::init(int width, int height) {
    (void)width;
    (void)height;
}

void Synthwave80sEffect::update(int width, int height, bool isTouchPressed, const lv_point_t& touchPoint) {
    (void)width;
    (void)height;
    (void)isTouchPressed;
    (void)touchPoint;
}

bool Synthwave80sEffect::invalidateDirtyAreas(lv_obj_t* canvas) {
    if (!canvas) return false;
    int width = lv_obj_get_width(canvas);
    int height = lv_obj_get_height(canvas);
    if (width <= 0 || height <= 0) return false;

    int32_t horizonY = static_cast<int32_t>(height * 0.58f);
    wallpaperInvalidateArea(canvas, {0, horizonY - 2, width - 1, height - 1});
    return true;
}

void Synthwave80sEffect::draw(lv_layer_t* layer, int width, int height, uint32_t tick) {
    const lv_area_t& clip = layer->_clip_area;
    int horizonY = (int)(height * 0.58f);

    if (clip.y1 <= horizonY + 2) {
        // 1. Sol Retro Neón
        lv_draw_rect_dsc_t sun_dsc;
        lv_draw_rect_dsc_init(&sun_dsc);
        sun_dsc.radius = LV_RADIUS_CIRCLE;
        sun_dsc.bg_color = lv_color_hex(0xff007f);
        sun_dsc.bg_opa = LV_OPA_COVER;

        int32_t sunX = width / 2;
        int32_t sunY = horizonY - 45;
        const int sunR = 55;
        lv_area_t sun_area = { (int16_t)(sunX - sunR), (int16_t)(sunY - sunR), (int16_t)(sunX + sunR), (int16_t)(sunY + sunR) };
        lv_draw_rect(layer, &sun_dsc, &sun_area);

        // Franjas horizontales de sombra en el Sol
        lv_draw_rect_dsc_t slit_dsc;
        lv_draw_rect_dsc_init(&slit_dsc);
        slit_dsc.bg_color = lv_color_hex(0x0a0d1a);
        slit_dsc.bg_opa = LV_OPA_COVER;
        for (int s = 0; s < 5; s++) {
            int32_t sy = sunY + s * 9 + 4;
            lv_area_t slit_area = { (int16_t)(sunX - sunR - 4), (int16_t)sy, (int16_t)(sunX + sunR + 4), (int16_t)(sy + 2 + s) };
            lv_draw_rect(layer, &slit_dsc, &slit_area);
        }

        // 2. Montañas Wireframe al Horizonte
        lv_draw_line_dsc_t m_dsc;
        lv_draw_line_dsc_init(&m_dsc);
        m_dsc.color = lv_color_hex(0x9d4edd);
        m_dsc.width = 2;
        static const int pks[] = { 0, 40, 80, 140, 200, 240, 310, 380, 440, 480 };
        static const int pkh[] = { 0, 35, 10, 50,  20,  60,  15,  45,  10,  0 };
        for (int i = 0; i < 9; i++) {
            m_dsc.p1.x = pks[i]; m_dsc.p1.y = horizonY - pkh[i];
            m_dsc.p2.x = pks[i + 1]; m_dsc.p2.y = horizonY - pkh[i + 1];
            lv_draw_line(layer, &m_dsc);
        }
    }

    if (clip.y2 >= horizonY - 2) {
        // 3. Malla 3D Perspectiva en Movimiento (Cyan Neón)
        lv_draw_line_dsc_t grid_dsc;
        lv_draw_line_dsc_init(&grid_dsc);
        grid_dsc.color = lv_color_hex(0x00f5d4);
        grid_dsc.width = 1;
        grid_dsc.opa = LV_OPA_80;

        int vpX = width / 2;
        for (int x = -100; x <= width + 100; x += 40) {
            grid_dsc.p1.x = vpX; grid_dsc.p1.y = horizonY;
            grid_dsc.p2.x = x; grid_dsc.p2.y = height;
            lv_draw_line(layer, &grid_dsc);
        }

        float gProgress = fmodf(tick * 1.6f, 30.0f);
        for (int i = 0; i < 8; i++) {
            float distRatio = (i * 30.0f + gProgress) / 240.0f;
            if (distRatio > 1.0f) continue;
            float lineY = horizonY + distRatio * distRatio * (height - horizonY);
            if (static_cast<int32_t>(lineY) + 2 < clip.y1 || static_cast<int32_t>(lineY) - 2 > clip.y2) continue;
            grid_dsc.p1.x = 0; grid_dsc.p1.y = (int32_t)lineY;
            grid_dsc.p2.x = width; grid_dsc.p2.y = (int32_t)lineY;
            lv_draw_line(layer, &grid_dsc);
        }
    }
}

} // namespace ui
} // namespace cbdos
