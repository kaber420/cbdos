#include "ConstellationEffect.hpp"
#include <cmath>

namespace cbdos {
namespace ui {

void ConstellationEffect::init(int width, int height) {
    initWallpaperParticles(m_particles, PARTICLE_COUNT, width, height);
}

void ConstellationEffect::update(int width, int height, bool isTouchPressed, const lv_point_t& touchPoint) {
    (void)isTouchPressed;
    (void)touchPoint;
    stepWallpaperParticles(m_particles, PARTICLE_COUNT, width, height);
}

void ConstellationEffect::draw(lv_layer_t* layer, int width, int height, uint32_t tick) {
    (void)width;
    (void)height;
    (void)tick;

    // 1. Líneas de constelación entre nodos cercanos (radio optimizado 95px)
    lv_draw_line_dsc_t conn_dsc;
    lv_draw_line_dsc_init(&conn_dsc);
    conn_dsc.color = lv_color_hex(0x4cc9f0);
    conn_dsc.width = 1;

    for (int i = 0; i < PARTICLE_COUNT; i++) {
        for (int j = i + 1; j < PARTICLE_COUNT; j++) {
            float dx = m_particles[i].x - m_particles[j].x;
            float dy = m_particles[i].y - m_particles[j].y;
            float distSq = dx * dx + dy * dy;

            constexpr float maxDistSq = 95.0f * 95.0f;
            if (distSq < maxDistSq) {
                float alphaRatio = 1.0f - (distSq / maxDistSq);
                conn_dsc.opa = (lv_opa_t)(alphaRatio * 85);

                conn_dsc.p1.x = (int32_t)m_particles[i].x;
                conn_dsc.p1.y = (int32_t)m_particles[i].y;
                conn_dsc.p2.x = (int32_t)m_particles[j].x;
                conn_dsc.p2.y = (int32_t)m_particles[j].y;
                lv_draw_line(layer, &conn_dsc);
            }
        }
    }

    // 2. Orbes / partículas vectoriales flotantes
    lv_draw_rect_dsc_t orb_dsc;
    for (int i = 0; i < PARTICLE_COUNT; i++) {
        lv_draw_rect_dsc_init(&orb_dsc);

        float pulse = sinf(m_particles[i].phase) * 0.25f + 0.75f;
        float currentRadius = m_particles[i].radius * pulse;

        orb_dsc.radius = LV_RADIUS_CIRCLE;
        orb_dsc.bg_color = (i % 2 == 0) ? lv_color_hex(0x00f5d4) : lv_color_hex(0x7209b7);
        orb_dsc.bg_opa = (lv_opa_t)(m_particles[i].alpha * pulse * 255.0f);

        lv_area_t orb_area = {
            (int16_t)(m_particles[i].x - currentRadius),
            (int16_t)(m_particles[i].y - currentRadius),
            (int16_t)(m_particles[i].x + currentRadius),
            (int16_t)(m_particles[i].y + currentRadius)
        };
        lv_draw_rect(layer, &orb_dsc, &orb_area);
    }
}

} // namespace ui
} // namespace cbdos
