#pragma once

#include "lvgl.h"

namespace cbdos {
namespace ui {

// Botón flotante de captura en lv_layer_top(). Llamar solo con el lock de LVGL tomado.
class CaptureFab {
public:
    static void setVisible(bool visible);
    static void restore(); // Aplica la preferencia persistida (arranque)

private:
    static void eventCb(lv_event_t* e);
    static lv_obj_t* s_btn;
    static bool s_moved;
};

} // namespace ui
} // namespace cbdos
