#pragma once
#include <lvgl.h>

namespace cbdos {
namespace ui {

// Modal global de aprobacion FIDO2 / WebAuthn.
// Se muestra automaticamente sobre lv_layer_top() cuando llega una solicitud
// real de registro o inicio de sesion desde el host USB, sin importar la vista activa.
class KerberosPromptModal {
public:
    static void update();
    static void show();
    static void hide();

private:
    static void approve_cb(lv_event_t* e);
    static void deny_cb(lv_event_t* e);

    static lv_obj_t* s_modalMask;
};

}  // namespace ui
}  // namespace cbdos
