#ifndef MATRIX_RAIN_EFFECT_HPP
#define MATRIX_RAIN_EFFECT_HPP

#include "IWallpaperEffect.hpp"

namespace cbdos {
namespace ui {

class MatrixRainEffect : public IWallpaperEffect {
public:
    void init(int width, int height) override;
    void update(int width, int height, bool isTouchPressed, const lv_point_t& touchPoint) override;
    void draw(lv_layer_t* layer, int width, int height, uint32_t tick) override;
    bool invalidateDirtyAreas(lv_obj_t* canvas) override;

private:
    static constexpr int MATRIX_COL_MAX = 64;
    static constexpr int MATRIX_TRAIL_MAX = 24;

    struct MatrixColumn {
        float y;
        float prevY;
        float speed;
        int length;
        int prevLength;
        int mutateCounter;
        char chars[MATRIX_TRAIL_MAX];
    };

    MatrixColumn m_cols[MATRIX_COL_MAX]{};
};

} // namespace ui
} // namespace cbdos

#endif // MATRIX_RAIN_EFFECT_HPP
