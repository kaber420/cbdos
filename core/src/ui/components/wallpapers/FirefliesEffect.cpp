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

void FirefliesEffect::draw(lv_layer_t* layer, int width, int height, uint32_t tick) {
    (void)tick;

    // 1. Silueta del bosque y pinos en la parte inferior
    lv_draw_rect_dsc_t tree_dsc;
    int forestY = (int)(height * 0.72f);

    lv_draw_rect_dsc_init(&tree_dsc);
    tree_dsc.bg_color = lv_color_hex(0x05130b);
    tree_dsc.bg_opa = LV_OPA_COVER;
    lv_area_t ground_area = { 0, (int16_t)forestY, (int16_t)width, (int16_t)height };
    lv_draw_rect(layer, &tree_dsc, &ground_area);

    static const int treeX[] = { 15, 65, 130, 195, 260, 330, 400, 445 };
    static const int treeH[] = { 110, 150, 95, 170, 125, 160, 105, 140 };

    for (int i = 0; i < 8; i++) {
        int tx = treeX[i];
        int th = treeH[i];
        int ty = forestY;

        tree_dsc.bg_color = lv_color_hex(0x080f0a);
        tree_dsc.radius = 2;
        lv_area_t trunk_area = { (int16_t)(tx + th / 6 - 3), (int16_t)(ty - 20), (int16_t)(tx + th / 6 + 3), (int16_t)ty };
        lv_draw_rect(layer, &tree_dsc, &trunk_area);

        tree_dsc.bg_color = (i % 2 == 0) ? lv_color_hex(0x0a1e12) : lv_color_hex(0x06150c);
        tree_dsc.radius = 12;

        for (int layerIdx = 0; layerIdx < 3; layerIdx++) {
            int layerW = (th / 3) + (2 - layerIdx) * 16;
            int layerY = ty - 20 - (layerIdx + 1) * (th / 4);
            lv_area_t p_area = { (int16_t)(tx + th / 6 - layerW / 2), (int16_t)layerY, (int16_t)(tx + th / 6 + layerW / 2), (int16_t)(layerY + 30) };
            lv_draw_rect(layer, &tree_dsc, &p_area);
        }
    }

    // 2. Partículas de luciérnagas vectoriales en movimiento y pulso de luz
    lv_draw_rect_dsc_t ff_dsc;
    for (int i = 0; i < PARTICLE_COUNT; i++) {
        lv_draw_rect_dsc_init(&ff_dsc);
        ff_dsc.radius = LV_RADIUS_CIRCLE;

        float pulse = sinf(m_particles[i].phase) * 0.45f + 0.55f;
        float currentRadius = (m_particles[i].radius * 0.6f + 2.0f);

        ff_dsc.bg_color = lv_color_hex(0xd4ff00);
        ff_dsc.bg_opa = (lv_opa_t)(m_particles[i].alpha * pulse * 100.0f);
        float auraR = currentRadius + 5.0f;
        lv_area_t aura_area = {
            (int16_t)(m_particles[i].x - auraR),
            (int16_t)(m_particles[i].y - auraR),
            (int16_t)(m_particles[i].x + auraR),
            (int16_t)(m_particles[i].y + auraR)
        };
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
