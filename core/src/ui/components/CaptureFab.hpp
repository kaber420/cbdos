#pragma once

#include "lvgl.h"

namespace cbdos {
namespace ui {

// Botón flotante de captura en lv_layer_top(). Llamar solo con el lock de LVGL tomado.
class CaptureFab {
public:
    static void setVisible(bool visible);
    static void restore(); // Aplica la preferencia persistida (arranque)
    static void syncState();

private:
    static void eventCb(lv_event_t* e);
    static lv_obj_t* s_btn;
    static lv_obj_t* s_lbl;
    static bool s_moved;
    static bool s_longPressed;
};

} // namespace ui
} // namespace cbdos
