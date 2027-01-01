#include "TouchSwarmEffect.hpp"
#include <cmath>

namespace cbdos {
namespace ui {

void TouchSwarmEffect::init(int width, int height) {
    initWallpaperParticles(m_particles, PARTICLE_COUNT, width, height);
    m_isTouchPressed = false;
    m_touchPoint = {0, 0};
}

void TouchSwarmEffect::update(int width, int height, bool isTouchPressed, const lv_point_t& touchPoint) {
    m_isTouchPressed = isTouchPressed;
    m_touchPoint = touchPoint;

    if (isTouchPressed) {
        for (int i = 0; i < PARTICLE_COUNT; i++) {
            float dx = touchPoint.x - m_particles[i].x;
            float dy = touchPoint.y - m_particles[i].y;
            float distSq = dx * dx + dy * dy;
            if (distSq > 1.0f) {
                float dist = sqrtf(distSq);
                float force = 1.2f / (dist + 12.0f);
                m_particles[i].vx += (dx / dist) * force * 18.0f;
                m_particles[i].vy += (dy / dist) * force * 18.0f;
            }
            m_particles[i].vx *= 0.93f;
            m_particles[i].vy *= 0.93f;
        }
    }

    stepWallpaperParticles(m_particles, PARTICLE_COUNT, width, height);
}

void TouchSwarmEffect::draw(lv_layer_t* layer, int width, int height, uint32_t tick) {
    (void)width;
    (void)height;

    if (m_isTouchPressed) {
        lv_draw_rect_dsc_t t_dsc;
        lv_draw_rect_dsc_init(&t_dsc);
        t_dsc.radius = LV_RADIUS_CIRCLE;
        t_dsc.bg_color = lv_color_hex(0x00f5d4);
        t_dsc.bg_opa = LV_OPA_30;
        float rPulse = sinf(tick * 0.2f) * 6.0f + 25.0f;
        lv_area_t t_area = {
            (int16_t)(m_touchPoint.x - rPulse),
            (int16_t)(m_touchPoint.y - rPulse),
            (int16_t)(m_touchPoint.x + rPulse),
            (int16_t)(m_touchPoint.y + rPulse)
        };
        lv_draw_rect(layer, &t_dsc, &t_area);

        lv_draw_line_dsc_t l_dsc;
        lv_draw_line_dsc_init(&l_dsc);
        l_dsc.color = lv_color_hex(0xff007f);
        l_dsc.width = 1;
        for (int i = 0; i < PARTICLE_COUNT; i++) {
            float dx = m_touchPoint.x - m_particles[i].x;
            float dy = m_touchPoint.y - m_particles[i].y;
            if (dx * dx + dy * dy < 180.0f * 180.0f) {
                l_dsc.opa = (lv_opa_t)120;
                l_dsc.p1.x = m_touchPoint.x; l_dsc.p1.y = m_touchPoint.y;
                l_dsc.p2.x = (int32_t)m_particles[i].x; l_dsc.p2.y = (int32_t)m_particles[i].y;
                lv_draw_line(layer, &l_dsc);
            }
        }
    }

    lv_draw_rect_dsc_t p_dsc;
    for (int i = 0; i < PARTICLE_COUNT; i++) {
        lv_draw_rect_dsc_init(&p_dsc);
        p_dsc.radius = LV_RADIUS_CIRCLE;
        p_dsc.bg_color = (i % 2 == 0) ? lv_color_hex(0x00f5d4) : lv_color_hex(0xff007f);
        p_dsc.bg_opa = LV_OPA_COVER;

        float pr = m_particles[i].radius * 0.8f + 2.0f;
        lv_area_t p_area = {
            (int16_t)(m_particles[i].x - pr),
            (int16_t)(m_particles[i].y - pr),
            (int16_t)(m_particles[i].x + pr),
            (int16_t)(m_particles[i].y + pr)
        };
        lv_draw_rect(layer, &p_dsc, &p_area);
    }
}

} // namespace ui
} // namespace cbdos
