#ifndef CONSTELLATION_EFFECT_HPP
#define CONSTELLATION_EFFECT_HPP

#include "IWallpaperEffect.hpp"
#include "ParticleSystem.hpp"

namespace cbdos {
namespace ui {

class ConstellationEffect : public IWallpaperEffect {
public:
    void init(int width, int height) override;
    void update(int width, int height, bool isTouchPressed, const lv_point_t& touchPoint) override;
    void draw(lv_layer_t* layer, int width, int height, uint32_t tick) override;
    bool invalidateDirtyAreas(lv_obj_t* canvas) override;

private:
    static constexpr int PARTICLE_COUNT = 16;
    WallpaperParticle m_particles[PARTICLE_COUNT]{};
};

} // namespace ui
} // namespace cbdos

#endif // CONSTELLATION_EFFECT_HPP
