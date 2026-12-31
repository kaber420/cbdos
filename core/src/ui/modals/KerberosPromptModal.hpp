#pragma once
#include <functional>
#include <lvgl.h>

namespace cbdos {
namespace ui {

// Modal global de aprobacion FIDO2 / WebAuthn.
// Gestionado por SystemModalCoordinator sobre lv_layer_top() con prioridad Critical,
// sin importar la vista activa.
class KerberosPromptModal {
public:
    static void update();
    static void show();
    static void hide();

private:
    static constexpr const char* MODAL_ID = "kerberos_fido2";

    static void approve_cb(lv_event_t* e);
    static void deny_cb(lv_event_t* e);
    static void cleanupControlsFromGroup();

    static lv_obj_t* s_modalMask;
    static lv_obj_t* s_btnDeny;
    static lv_obj_t* s_btnApprove;
    static std::function<void()> s_onDone;
};

}  // namespace ui
}  // namespace cbdos
