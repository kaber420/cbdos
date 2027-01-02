#ifndef TOUCH_SWARM_EFFECT_HPP
#define TOUCH_SWARM_EFFECT_HPP

#include "IWallpaperEffect.hpp"
#include "ParticleSystem.hpp"

namespace cbdos {
namespace ui {

class TouchSwarmEffect : public IWallpaperEffect {
public:
    void init(int width, int height) override;
    void update(int width, int height, bool isTouchPressed, const lv_point_t& touchPoint) override;
    void draw(lv_layer_t* layer, int width, int height, uint32_t tick) override;
    bool invalidateDirtyAreas(lv_obj_t* canvas) override;

private:
    static constexpr int PARTICLE_COUNT = 16;
    WallpaperParticle m_particles[PARTICLE_COUNT]{};
    bool m_isTouchPressed = false;
    bool m_wasTouchPressed = false;
    lv_point_t m_touchPoint{0, 0};
    lv_point_t m_prevTouchPoint{0, 0};
};

} // namespace ui
} // namespace cbdos

#endif // TOUCH_SWARM_EFFECT_HPP
