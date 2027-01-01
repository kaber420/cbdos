#ifndef I_WALLPAPER_EFFECT_HPP
#define I_WALLPAPER_EFFECT_HPP

#include <lvgl.h>
#include <cstdint>

namespace cbdos {
namespace ui {

/**
 * @brief Interfaz base para efectos de fondo animado en LVGL 9.5.
 * Cada efecto encapsula únicamente su propio estado en RAM y se instancia bajo demanda.
 */
class IWallpaperEffect {
public:
    virtual ~IWallpaperEffect() = default;

    virtual void init(int width, int height) = 0;
    virtual void update(int width, int height, bool isTouchPressed, const lv_point_t& touchPoint) = 0;
    virtual void draw(lv_layer_t* layer, int width, int height, uint32_t tick) = 0;
};

} // namespace ui
} // namespace cbdos

#endif // I_WALLPAPER_EFFECT_HPP
