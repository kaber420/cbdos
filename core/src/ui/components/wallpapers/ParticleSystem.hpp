#ifndef WALLPAPER_PARTICLE_SYSTEM_HPP
#define WALLPAPER_PARTICLE_SYSTEM_HPP

#include <cstdlib>

namespace cbdos {
namespace ui {

struct WallpaperParticle {
    float x;
    float y;
    float prevX;
    float prevY;
    float vx;
    float vy;
    float radius;
    float alpha;
    float pulseSpeed;
    float phase;
};

/**
 * @brief Inicializa un arreglo de partículas con posiciones, velocidades y fases aleatorias.
 */
inline void initWallpaperParticles(WallpaperParticle* particles, int count, int width, int height) {
    const int w = (width > 0) ? width : 480;
    const int h = (height > 0) ? height : 800;
    for (int i = 0; i < count; i++) {
        particles[i].x = static_cast<float>(rand() % w);
        particles[i].y = static_cast<float>(rand() % h);
        particles[i].prevX = particles[i].x;
        particles[i].prevY = particles[i].y;
        particles[i].vx = ((rand() % 100) / 100.0f - 0.5f) * 1.0f;
        particles[i].vy = ((rand() % 100) / 100.0f - 0.5f) * 1.0f;
        particles[i].radius = 4.0f + (rand() % 10);
        particles[i].alpha = 0.35f + ((rand() % 45) / 100.0f);
        particles[i].pulseSpeed = 0.02f + ((rand() % 4) / 100.0f);
        particles[i].phase = static_cast<float>(rand() % 360);
    }
}

/**
 * @brief Avanza la cinemática básica de partículas con rebote en bordes.
 */
inline void stepWallpaperParticles(WallpaperParticle* particles, int count, int width, int height) {
    for (int i = 0; i < count; i++) {
        particles[i].prevX = particles[i].x;
        particles[i].prevY = particles[i].y;
        particles[i].x += particles[i].vx;
        particles[i].y += particles[i].vy;
        particles[i].phase += particles[i].pulseSpeed;

        if (particles[i].x < 0 || particles[i].x > width) particles[i].vx *= -1.0f;
        if (particles[i].y < 0 || particles[i].y > height) particles[i].vy *= -1.0f;
    }
}

} // namespace ui
} // namespace cbdos

#endif // WALLPAPER_PARTICLE_SYSTEM_HPP
