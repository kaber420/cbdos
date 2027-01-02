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

bool ConstellationEffect::invalidateDirtyAreas(lv_obj_t* canvas) {
    constexpr float maxDistSq = 95.0f * 95.0f;
    lv_area_t rects[PARTICLE_COUNT];

    for (int i = 0; i < PARTICLE_COUNT; i++) {
        const int32_t r = static_cast<int32_t>(ceilf(m_particles[i].radius)) + 3;
        const lv_area_t oldOrbRect = wallpaperMakeRect(
            static_cast<int32_t>(m_particles[i].prevX),
            static_cast<int32_t>(m_particles[i].prevY),
            static_cast<int32_t>(m_particles[i].prevX),
            static_cast<int32_t>(m_particles[i].prevY),
            r
        );
        const lv_area_t newOrbRect = wallpaperMakeRect(
            static_cast<int32_t>(m_particles[i].x),
            static_cast<int32_t>(m_particles[i].y),
            static_cast<int32_t>(m_particles[i].x),
            static_cast<int32_t>(m_particles[i].y),
            r
        );
        rects[i] = wallpaperJoinAreas(oldOrbRect, newOrbRect);
    }

    for (int i = 0; i < PARTICLE_COUNT; i++) {
        for (int j = i + 1; j < PARTICLE_COUNT; j++) {
            float prevDx = m_particles[i].prevX - m_particles[j].prevX;
            float prevDy = m_particles[i].prevY - m_particles[j].prevY;
            if (prevDx * prevDx + prevDy * prevDy < maxDistSq) {
                rects[i] = wallpaperJoinAreas(rects[i], wallpaperMakeRect(
                    static_cast<int32_t>(m_particles[i].prevX),
                    static_cast<int32_t>(m_particles[i].prevY),
                    static_cast<int32_t>(m_particles[j].prevX),
                    static_cast<int32_t>(m_particles[j].prevY),
                    3
                ));
            }

            float curDx = m_particles[i].x - m_particles[j].x;
            float curDy = m_particles[i].y - m_particles[j].y;
            if (curDx * curDx + curDy * curDy < maxDistSq) {
                rects[i] = wallpaperJoinAreas(rects[i], wallpaperMakeRect(
                    static_cast<int32_t>(m_particles[i].x),
                    static_cast<int32_t>(m_particles[i].y),
                    static_cast<int32_t>(m_particles[j].x),
                    static_cast<int32_t>(m_particles[j].y),
                    3
                ));
            }
        }
    }

    for (int i = 0; i < PARTICLE_COUNT; i++) {
        wallpaperInvalidateArea(canvas, rects[i]);
    }

    return true;
}

void ConstellationEffect::draw(lv_layer_t* layer, int width, int height, uint32_t tick) {
    (void)width;
    (void)height;
    (void)tick;
    const lv_area_t& clip = layer->_clip_area;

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
                lv_area_t lineBox = wallpaperMakeRect(
                    static_cast<int32_t>(m_particles[i].x),
                    static_cast<int32_t>(m_particles[i].y),
                    static_cast<int32_t>(m_particles[j].x),
                    static_cast<int32_t>(m_particles[j].y),
                    2
                );
                if (!wallpaperAreasIntersect(lineBox, clip)) continue;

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
        float pulse = sinf(m_particles[i].phase) * 0.25f + 0.75f;
        float currentRadius = m_particles[i].radius * pulse;

        lv_area_t orb_area = {
            (int16_t)(m_particles[i].x - currentRadius),
            (int16_t)(m_particles[i].y - currentRadius),
            (int16_t)(m_particles[i].x + currentRadius),
            (int16_t)(m_particles[i].y + currentRadius)
        };
        if (!wallpaperAreasIntersect(wallpaperMakeRect(orb_area.x1, orb_area.y1, orb_area.x2, orb_area.y2, 1), clip)) {
            continue;
        }

        lv_draw_rect_dsc_init(&orb_dsc);

        orb_dsc.radius = LV_RADIUS_CIRCLE;
        orb_dsc.bg_color = (i % 2 == 0) ? lv_color_hex(0x00f5d4) : lv_color_hex(0x7209b7);
        orb_dsc.bg_opa = (lv_opa_t)(m_particles[i].alpha * pulse * 255.0f);

        lv_draw_rect(layer, &orb_dsc, &orb_area);
    }
}

} // namespace ui
} // namespace cbdos
