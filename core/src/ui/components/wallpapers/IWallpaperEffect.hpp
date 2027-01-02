#ifndef I_WALLPAPER_EFFECT_HPP
#define I_WALLPAPER_EFFECT_HPP

#include <lvgl.h>
#include <algorithm>
#include <cstdint>

namespace cbdos {
namespace ui {

inline bool wallpaperAreasIntersect(const lv_area_t& a, const lv_area_t& b) {
    return !(a.x2 < b.x1 || a.x1 > b.x2 || a.y2 < b.y1 || a.y1 > b.y2);
}

inline lv_area_t wallpaperJoinAreas(const lv_area_t& a, const lv_area_t& b) {
    return {
        std::min(a.x1, b.x1),
        std::min(a.y1, b.y1),
        std::max(a.x2, b.x2),
        std::max(a.y2, b.y2)
    };
}

inline lv_area_t wallpaperMakeRect(int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t pad = 0) {
    if (x1 > x2) std::swap(x1, x2);
    if (y1 > y2) std::swap(y1, y2);
    return {
        x1 - pad,
        y1 - pad,
        x2 + pad,
        y2 + pad
    };
}

inline void wallpaperInvalidateArea(lv_obj_t* canvas, const lv_area_t& localArea) {
    if (!canvas) return;

    lv_area_t objCoords;
    lv_obj_get_coords(canvas, &objCoords);

    lv_area_t a = {
        localArea.x1 + objCoords.x1,
        localArea.y1 + objCoords.y1,
        localArea.x2 + objCoords.x1,
        localArea.y2 + objCoords.y1
    };

    if (a.x1 < objCoords.x1) a.x1 = objCoords.x1;
    if (a.y1 < objCoords.y1) a.y1 = objCoords.y1;
    if (a.x2 > objCoords.x2) a.x2 = objCoords.x2;
    if (a.y2 > objCoords.y2) a.y2 = objCoords.y2;

    if (a.x1 <= a.x2 && a.y1 <= a.y2) {
        lv_obj_invalidate_area(canvas, &a);
    }
}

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

    virtual bool invalidateDirtyAreas(lv_obj_t* canvas) {
        (void)canvas;
        return false; // Fallback: invalidación completa del canvas
    }
};

} // namespace ui
} // namespace cbdos

#endif // I_WALLPAPER_EFFECT_HPP
