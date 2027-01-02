#include "FirefliesEffect.hpp"
#include <cmath>

namespace cbdos {
namespace ui {

void FirefliesEffect::init(int width, int height) {
    initWallpaperParticles(m_particles, PARTICLE_COUNT, width, height);
}

void FirefliesEffect::update(int width, int height, bool isTouchPressed, const lv_point_t& touchPoint) {
    (void)isTouchPressed;
    (void)touchPoint;
    stepWallpaperParticles(m_particles, PARTICLE_COUNT, width, height);
}

bool FirefliesEffect::invalidateDirtyAreas(lv_obj_t* canvas) {
    for (int i = 0; i < PARTICLE_COUNT; i++) {
        const int32_t r = static_cast<int32_t>(ceilf(m_particles[i].radius * 0.6f + 7.0f)) + 3;
        const lv_area_t oldRect = wallpaperMakeRect(
            static_cast<int32_t>(m_particles[i].prevX),
            static_cast<int32_t>(m_particles[i].prevY),
            static_cast<int32_t>(m_particles[i].prevX),
            static_cast<int32_t>(m_particles[i].prevY),
            r
        );
        const lv_area_t newRect = wallpaperMakeRect(
            static_cast<int32_t>(m_particles[i].x),
            static_cast<int32_t>(m_particles[i].y),
            static_cast<int32_t>(m_particles[i].x),
            static_cast<int32_t>(m_particles[i].y),
            r
        );
        wallpaperInvalidateArea(canvas, wallpaperJoinAreas(oldRect, newRect));
    }
    return true;
}

void FirefliesEffect::draw(lv_layer_t* layer, int width, int height, uint32_t tick) {
    (void)tick;
    const lv_area_t& clip = layer->_clip_area;

    // 1. Silueta del bosque y pinos en la parte inferior
    lv_draw_rect_dsc_t tree_dsc;
    int forestY = (int)(height * 0.72f);

    lv_draw_rect_dsc_init(&tree_dsc);
    tree_dsc.bg_color = lv_color_hex(0x05130b);
    tree_dsc.bg_opa = LV_OPA_COVER;
    lv_area_t ground_area = { 0, (int16_t)forestY, (int16_t)width, (int16_t)height };
    if (wallpaperAreasIntersect(ground_area, clip)) {
        lv_draw_rect(layer, &tree_dsc, &ground_area);
    }

    static const int treeX[] = { 15, 65, 130, 195, 260, 330, 400, 445 };
    static const int treeH[] = { 110, 150, 95, 170, 125, 160, 105, 140 };

    for (int i = 0; i < 8; i++) {
        int tx = treeX[i];
        int th = treeH[i];
        int ty = forestY;

        tree_dsc.bg_color = lv_color_hex(0x080f0a);
        tree_dsc.radius = 2;
        lv_area_t trunk_area = { (int16_t)(tx + th / 6 - 3), (int16_t)(ty - 20), (int16_t)(tx + th / 6 + 3), (int16_t)ty };
        if (wallpaperAreasIntersect(trunk_area, clip)) {
            lv_draw_rect(layer, &tree_dsc, &trunk_area);
        }

        tree_dsc.bg_color = (i % 2 == 0) ? lv_color_hex(0x0a1e12) : lv_color_hex(0x06150c);
        tree_dsc.radius = 12;

        for (int layerIdx = 0; layerIdx < 3; layerIdx++) {
            int layerW = (th / 3) + (2 - layerIdx) * 16;
            int layerY = ty - 20 - (layerIdx + 1) * (th / 4);
            lv_area_t p_area = { (int16_t)(tx + th / 6 - layerW / 2), (int16_t)layerY, (int16_t)(tx + th / 6 + layerW / 2), (int16_t)(layerY + 30) };
            if (wallpaperAreasIntersect(p_area, clip)) {
                lv_draw_rect(layer, &tree_dsc, &p_area);
            }
        }
    }

    // 2. Partículas de luciérnagas vectoriales en movimiento y pulso de luz
    lv_draw_rect_dsc_t ff_dsc;
    for (int i = 0; i < PARTICLE_COUNT; i++) {
        float currentRadius = (m_particles[i].radius * 0.6f + 2.0f);
        float auraR = currentRadius + 5.0f;
        lv_area_t aura_area = {
            (int16_t)(m_particles[i].x - auraR),
            (int16_t)(m_particles[i].y - auraR),
            (int16_t)(m_particles[i].x + auraR),
            (int16_t)(m_particles[i].y + auraR)
        };
        if (!wallpaperAreasIntersect(wallpaperMakeRect(aura_area.x1, aura_area.y1, aura_area.x2, aura_area.y2, 1), clip)) {
            continue;
        }

        lv_draw_rect_dsc_init(&ff_dsc);
        ff_dsc.radius = LV_RADIUS_CIRCLE;

        float pulse = sinf(m_particles[i].phase) * 0.45f + 0.55f;

        ff_dsc.bg_color = lv_color_hex(0xd4ff00);
        ff_dsc.bg_opa = (lv_opa_t)(m_particles[i].alpha * pulse * 100.0f);
        lv_draw_rect(layer, &ff_dsc, &aura_area);

        ff_dsc.bg_color = lv_color_hex(0xffff99);
        ff_dsc.bg_opa = (lv_opa_t)(m_particles[i].alpha * pulse * 255.0f);
        lv_area_t core_area = {
            (int16_t)(m_particles[i].x - currentRadius),
            (int16_t)(m_particles[i].y - currentRadius),
            (int16_t)(m_particles[i].x + currentRadius),
            (int16_t)(m_particles[i].y + currentRadius)
        };
        lv_draw_rect(layer, &ff_dsc, &core_area);
    }
}

} // namespace ui
} // namespace cbdos
