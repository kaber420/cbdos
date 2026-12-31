# Especificación: Sistema Unificado de Notificaciones, Coordinador de Modales y Foco `lv_group`

**Documento:** `specs/architecture/especificacion_notificaciones_modales_y_foco_lvgl.md`  
**Fecha:** 30 de diciembre de 2026  
**Estado:** Implementado (Hito 1)  
**Ámbito:** `core/` (multi-target ESP32-P4 y ESP32-S3, LVGL v9.5 estricto)

---

## 1. Objetivo

Centralizar en el núcleo del SO las tres formas de interrupción visual para evitar colisiones en `lv_layer_top()`, eliminar polling innecesario y preservar el foco de teclado físico (`lv_group`):

1. **Toasts efímeros** (`UIManager::showNotification()`).
2. **Notificaciones persistentes en RAM** (`NotificationCenter` + indicador `HeaderBar` + lista en `QuickSettingsPanel`).
3. **Modales interactivos de sistema** (`SystemModalCoordinator`).

---

## 2. `NotificationCenter` (Core)

**Archivos:**
- [notifications.hpp](file:///home/kaber420/Documentos/proyectos/cbdos/core/include/cbdos/notifications.hpp)
- [NotificationCenter.cpp](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/system/NotificationCenter.cpp)

**Diseño:**
- Namespace `cbdos::notifications`, singleton thread-safe (`std::mutex` + `std::atomic<bool> m_dirty`).
- Sin dependencia de LVGL en `core/src/system/`; usa `cbdos::system::getTimeMs()` para sellado temporal.
- **Límites acotados en RAM:** `MAX_NOTIFICATIONS = 20`, `MAX_PENDING_TOASTS = 6`.
- **Deduplicación por `id`:** si ya existe un aviso con el mismo `id`, se actualiza *in-place* y se mueve al frente (evita spam). Si el `id` llega vacío se genera `notif_<seq>`.
- **Expulsión inteligente:** al alcanzar el máximo, expulsa la notificación más antigua de menor prioridad (`Low < Normal < High < Critical`).
- **Drenado reactivo:** `UIManager::update()` consume `consumePendingToasts()` y `consumeDirty()` en el hilo LVGL.

**API principal:**
```cpp
NotificationItem item;
item.id = "wifi_status";
item.title = "Wi-Fi conectado";
item.body = "192.168.1.42";
item.priority = Priority::Normal;
item.onClick = []() { /* abrir vista opcional */ };

PushOptions opts;
opts.showToast = true;
opts.toastDurationMs = 2500;

NotificationCenter::getInstance().push(item, opts);
```

---

## 3. `SystemModalCoordinator` (Arbitraje en `lv_layer_top()`)

**Archivos:**
- [SystemModalCoordinator.hpp](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/modals/SystemModalCoordinator.hpp)
- [SystemModalCoordinator.cpp](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/modals/SystemModalCoordinator.cpp)

**Diseño:**
- Cualquier app o servicio (desde cualquier hilo) encola un `SystemModalRequest` con `enqueue()`:
  - `id`: deduplicación contra modal activo y cola pendiente.
  - `priority`: `Normal`, `High`, `Critical` (FIFO dentro de la misma prioridad).
  - `builder(lv_obj_t* layerTop, std::function<void()> onDone)`: crea únicamente la UI del modal y llama `onDone()` al cerrar.
  - `onDismissed`: callback opcional tras cerrar.
- `SystemModalCoordinator::update()` se ejecuta dentro de `UIManager::update()` (hilo LVGL):
  - Garantiza **un solo modal activo a la vez**.
  - Guarda el widget enfocado en `lv_group_get_default()` y cierra el teclado virtual (`UIManager::closeKeyboard()`).
  - Al cerrar, restaura el foco **síncronamente antes** de ejecutar `lv_obj_delete_async()`.
  - Si un modal es borrado externamente (`!lv_obj_is_valid`), limpia el estado y despacha el siguiente en cola.

---

## 4. Integración UI y Foco `lv_group`

- **[HeaderBar](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/components/HeaderBar.cpp):**
  - Indicador `m_labelBell` (`LV_SYMBOL_BELL`) en `m_rightBox`.
  - Oculto cuando `count == 0`, ámbar (`#FBBF24`) con no leídas, gris (`#94A3B8`) si todas se leyeron.
  - Clicable fuera de `CBDOS_FEATURE_KIOSK_LOCK` (abre `QuickSettingsPanel`).
  - Compatible con `TopBar`, `SideBarDocked` y `SideBarOverlay`.
- **[QuickSettingsPanel](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/components/QuickSettingsPanel.cpp):**
  - Sección dinámica de notificaciones con tarjetas clicables (borde lateral según prioridad, `onClick` + `dismiss`) y botón `"Limpiar todo"`.
  - Marca leídas las notificaciones al abrir (`markAllRead()`).
  - Registra controles en `lv_group_get_default()`, soporta cierre con `LV_KEY_ESC` y remueve/restaura foco síncronamente **antes** de `lv_obj_delete_async()`.
- **[UIManager](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/UIManager.cpp):**
  - `m_focusStack` paralelo a `m_viewStack`: guarda el foco al hacer `pushView()` y lo restaura al hacer `popView()`, limpiándolo en `switchView()`.
  - Drena `NotificationCenter` y llama `SystemModalCoordinator::update()` en `UIManager::update()`.

---

## 5. Estado de Migración de Modales

| Modal | Estado | Notas |
| :--- | :--- | :--- |
| `KerberosPromptModal` | **Migrado** | ID `"kerberos_fido2"`, prioridad `Critical`, limpia `btnDeny`/`btnApprove` del `lv_group`. |
| `PermissionPromptModal` | **Implementado (Hito 2)** | Montado directamente sobre `SystemModalCoordinator` (`High`), con contexto por instancia. |
| `StaffPinModal` | Pendiente | Candidato directo a migración (`High`). |
| `UsbModal` | Pendiente | Candidato a migración (`Normal`). |
| `AboutModal`, `DiagnosticsModal`, `LanguageModal` | Pendiente | Candidatos a migración (`Normal`). |
| `LockPinModal` | Pendiente (precaución) | Revisar caso `fullScreen = true` (lockscreen) antes de migrar para no bloquear desbloqueo. |

---

## 6. Siguiente Paso

Implementar el **Hito 2** según [plan_gestor_permisos_y_control_panel.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/architecture/plan_gestor_permisos_y_control_panel.md).
