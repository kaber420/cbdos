#include "MatrixRainEffect.hpp"
#include <cstdlib>

namespace cbdos {
namespace ui {

static const char MATRIX_GLYPHS[] = "0123456789ABCDEFHIJKLMNOPQRSTUVWXYZ*#@$%&+-=<>?:/";
static constexpr size_t MATRIX_GLYPH_COUNT = sizeof(MATRIX_GLYPHS) - 1;

static inline char getRandomMatrixChar() {
    return MATRIX_GLYPHS[rand() % MATRIX_GLYPH_COUNT];
}

static inline int getMatrixColStep(int width) {
    if (width <= 320) return 14;
    if (width >= 600) return 26;
    return 18;
}

void MatrixRainEffect::init(int width, int height) {
    (void)width;
    (void)height;
    for (int i = 0; i < MATRIX_COL_MAX; i++) {
        m_cols[i].y = static_cast<float>(-(rand() % 400));
        m_cols[i].prevY = m_cols[i].y;
        m_cols[i].speed = 3.5f + static_cast<float>(rand() % 50) / 10.0f;
        m_cols[i].length = 8 + (rand() % (MATRIX_TRAIL_MAX - 8));
        m_cols[i].prevLength = m_cols[i].length;
        m_cols[i].mutateCounter = rand() % 6;
        for (int j = 0; j < MATRIX_TRAIL_MAX; j++) {
            m_cols[i].chars[j] = getRandomMatrixChar();
        }
    }
}

void MatrixRainEffect::update(int width, int height, bool isTouchPressed, const lv_point_t& touchPoint) {
    int colStep = getMatrixColStep(width);
    int maxCols = width / colStep;
    if (maxCols > MATRIX_COL_MAX) maxCols = MATRIX_COL_MAX;

    int charHeight = (width <= 320) ? 14 : 16;

    for (int i = 0; i < maxCols; i++) {
        m_cols[i].prevY = m_cols[i].y;
        m_cols[i].prevLength = m_cols[i].length;
        m_cols[i].y += m_cols[i].speed;

        m_cols[i].mutateCounter++;
        if (m_cols[i].mutateCounter >= 3) {
            m_cols[i].mutateCounter = 0;
            int idx = rand() % m_cols[i].length;
            m_cols[i].chars[idx] = getRandomMatrixChar();
        }

        if (isTouchPressed) {
            int colX = i * colStep + (colStep / 2);
            int distTouchX = abs(touchPoint.x - colX);
            if (distTouchX < 50) {
                m_cols[i].y += 5.0f;
                m_cols[i].chars[0] = getRandomMatrixChar();
            }
        }

        if (m_cols[i].y - (m_cols[i].length * charHeight) > height) {
            m_cols[i].y = static_cast<float>(-(rand() % 160));
            m_cols[i].speed = 3.5f + static_cast<float>(rand() % 50) / 10.0f;
            m_cols[i].length = 8 + (rand() % (MATRIX_TRAIL_MAX - 8));
            for (int j = 0; j < MATRIX_TRAIL_MAX; j++) {
                m_cols[i].chars[j] = getRandomMatrixChar();
            }
        }
    }
}

bool MatrixRainEffect::invalidateDirtyAreas(lv_obj_t* canvas) {
    if (!canvas) return false;
    int width = lv_obj_get_width(canvas);
    int height = lv_obj_get_height(canvas);
    if (width <= 0 || height <= 0) return false;

    int colStep = getMatrixColStep(width);
    int charHeight = (width <= 320) ? 14 : 16;
    int maxCols = width / colStep;
    if (maxCols > MATRIX_COL_MAX) maxCols = MATRIX_COL_MAX;

    int colsPerBucket = (maxCols + 15) / 16;
    if (colsPerBucket < 1) colsPerBucket = 1;

    for (int startCol = 0; startCol < maxCols; startCol += colsPerBucket) {
        int endCol = std::min(startCol + colsPerBucket, maxCols);
        bool hasArea = false;
        lv_area_t bucketArea{};

        for (int i = startCol; i < endCol; i++) {
            int32_t x1 = i * colStep;
            int32_t x2 = x1 + colStep + 2;

            int32_t oldY1 = static_cast<int32_t>(m_cols[i].prevY - (m_cols[i].prevLength - 1) * charHeight) - 2;
            int32_t oldY2 = static_cast<int32_t>(m_cols[i].prevY + charHeight) + 2;
            if (oldY1 < 0) oldY1 = 0;
            if (oldY2 >= height) oldY2 = height - 1;
            if (oldY1 <= oldY2) {
                lv_area_t oldArea = { x1, oldY1, x2, oldY2 };
                bucketArea = hasArea ? wallpaperJoinAreas(bucketArea, oldArea) : oldArea;
                hasArea = true;
            }

            int32_t newY1 = static_cast<int32_t>(m_cols[i].y - (m_cols[i].length - 1) * charHeight) - 2;
            int32_t newY2 = static_cast<int32_t>(m_cols[i].y + charHeight) + 2;
            if (newY1 < 0) newY1 = 0;
            if (newY2 >= height) newY2 = height - 1;
            if (newY1 <= newY2) {
                lv_area_t newArea = { x1, newY1, x2, newY2 };
                bucketArea = hasArea ? wallpaperJoinAreas(bucketArea, newArea) : newArea;
                hasArea = true;
            }
        }

        if (hasArea) {
            wallpaperInvalidateArea(canvas, bucketArea);
        }
    }

    return true;
}

void MatrixRainEffect::draw(lv_layer_t* layer, int width, int height, uint32_t tick) {
    (void)tick;
    const lv_area_t& clip = layer->_clip_area;

    int colStep = getMatrixColStep(width);
    int charHeight = (width <= 320) ? 14 : 16;
    int maxCols = width / colStep;
    if (maxCols > MATRIX_COL_MAX) maxCols = MATRIX_COL_MAX;

    const lv_font_t* font = (width <= 320) ? &lv_font_montserrat_12 : &lv_font_montserrat_14;

    lv_draw_label_dsc_t label_dsc;
    lv_draw_label_dsc_init(&label_dsc);
    label_dsc.font = font;

    for (int i = 0; i < maxCols; i++) {
        int colX = i * colStep + 2;
        if (colX + colStep < clip.x1 || colX > clip.x2) continue;

        float headY = m_cols[i].y;
        int len = m_cols[i].length;

        for (int j = 0; j < len; j++) {
            int glyphY = (int)(headY - (j * charHeight));
            if (glyphY < -charHeight || glyphY > height + charHeight) continue;
            if (glyphY + charHeight < clip.y1 || glyphY > clip.y2) continue;

            char singleChar[2] = { m_cols[i].chars[j], '\0' };
            label_dsc.text = singleChar;

            if (j == 0) {
                label_dsc.color = lv_color_hex(0xeaffea);
                label_dsc.opa = LV_OPA_COVER;
            } else if (j < 3) {
                label_dsc.color = lv_color_hex(0x00ff41);
                label_dsc.opa = LV_OPA_90;
            } else if (j < len / 2) {
                label_dsc.color = lv_color_hex(0x00b82b);
                label_dsc.opa = LV_OPA_70;
            } else {
                label_dsc.color = lv_color_hex(0x004d13);
                float fade = 1.0f - ((float)j / (float)len);
                label_dsc.opa = (lv_opa_t)(fade * 160.0f + 30.0f);
            }

            lv_area_t char_area = {
                (int16_t)colX,
                (int16_t)glyphY,
                (int16_t)(colX + colStep),
                (int16_t)(glyphY + charHeight)
            };
            lv_draw_label(layer, &label_dsc, &char_area);
        }
    }
}

} // namespace ui
} // namespace cbdos
