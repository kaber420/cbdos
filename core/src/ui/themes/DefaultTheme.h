#ifndef DEFAULT_THEME_H
#define DEFAULT_THEME_H

#include <lvgl.h>

class DefaultTheme {
public:
    static void applyFlatBg(lv_obj_t* obj);
    static void applyRaisedCard(lv_obj_t* obj, int32_t radius = 16);
    static void applySunkenCard(lv_obj_t* obj, int32_t radius = 16);
    static void applyButton(lv_obj_t* obj, int32_t radius = 20);
    static void applyTextArea(lv_obj_t* obj, int32_t radius = 10);
    static void disableScroll(lv_obj_t* obj);

    static lv_color_t getBgColor();
    static lv_color_t getPrimaryAccent();
    static lv_color_t getSecondaryAccent();
    static lv_color_t getTextColor();
    static lv_color_t getMutedTextColor();
};

#endif
