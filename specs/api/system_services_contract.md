# Contrato de Servicios del Sistema (CBDos)

> **Regla fundamental para aplicaciones (`apps/`):**  
> Todo servicio transversal provisto por `core/` **debe consumirse directamente**. Queda prohibido reimplementar dentro de una aplicación mecanismos propios de notificaciones/toasts, modales flotantes de sistema, gestión de permisos, bloqueo por PIN o acceso directo al sensor de cámara saltándose el broker.

---

## 1. Mapa Rápido: Qué usar para cada necesidad

| Necesidad | Servicio / API Oficial | Header | Quién lo renderiza / gestiona | Prohibido hacer en la app |
| :--- | :--- | :--- | :--- | :--- |
| **Notificaciones y Toasts** | `cbdos::notifications::NotificationCenter` | `core/include/cbdos/notifications.hpp` | `UIManager` (toast) + `QuickSettingsPanel` (bandeja) | Crear overlays, banners o toasts locales dentro de la vista de la app. |
| **Permisos de Hardware / Privacidad** | `cbdos::permissions::PermissionManager` | `core/include/cbdos/permissions.hpp` | `PermissionPromptModal` + indicador de privacidad / 1-Tap Cut en `UIManager` / `HeaderBar` | Acceder a cámara, micrófono, HID, red o JP1 sin solicitar capacidad ni registrar uso activo. |
| **Modales Globales del Sistema** | `cbdos::ui::SystemModalCoordinator` | `core/src/ui/modals/SystemModalCoordinator.hpp` | `UIManager::update()` en `lv_layer_top()` | Crear objetos directos en `lv_layer_top()` compitiendo por foco/teclado. |
| **Bloqueo y PIN** | `cbdos::security::LockService` | `core/include/cbdos/security.hpp` | `LockPinModal` + NVS `cbdos_sec` | Implementar validadores de PIN o pantallas de bloqueo independientes. |
| **Cámara (Preview / Foto / QR)** | `cbdos::camera::CameraBroker` | `core/include/cbdos/camera.hpp` | `CameraBroker` + `PermissionManager` | Abrir o capturar el sensor de cámara directamente desde la app. |
| **Registro de Apps, Iconos e i18n** | `apps/main/<app>/` + `gen_apps` | `apps/apps_registry.hpp` | `AppRegistry` + script `gen_apps` | Hardcodear entradas en el Dashboard o mezclar strings de la app en `core/src/system/language.cpp`. |

---

## 2. Detalle de Consumo por Servicio

### 2.1 Notificaciones y Toasts (`NotificationCenter`)
- **Thread-safe:** Puede llamarse desde tareas de fondo, callbacks de red/hardware o hilo LVGL.
- **Deduplicación por `id`:** Si se envía el mismo `id`, actualiza la notificación existente en lugar de duplicarla.
- **Drenado reactivo:** `UIManager::update()` consume `consumePendingToasts()` y `QuickSettingsPanel` consume `consumeDirty()`. No requiere polling en la app.

```cpp
#include "cbdos/notifications.hpp"

using namespace cbdos::notifications;

NotificationItem item;
item.id = "mi_app.evento";
item.title = "Evento";
item.body = "Operación completada";
item.sourceApp = "MiApp";
item.priority = Priority::Normal;

PushOptions opts;
opts.showToast = true;        // Muestra toast global en UIManager
opts.toastDurationMs = 3000;

NotificationCenter::getInstance().push(item, opts);
```

> Para mensajes efímeros simples desde UI también existe `cbdos::ui::UIManager::showToast(msg, durationMs)` / `showNotification(...)`, que delegan al sistema central sin crear lógica local en la app.

### 2.2 Permisos y Uso Activo (`PermissionManager`)
- **Modelo Zero-Trust:** `SystemNative` puede recordar reglas (`PerApp`) si la política global no es `AskEveryTime` o `Blocked`; `LuaScript` y `External` siempre preguntan.
- **Uso activo obligatorio:** Al usar Cámara, Micrófono, HID, Red o JP1, registrar la sesión con `beginActiveUsage(cap, appName, onRevoke)` y liberarla con `endActiveUsage(token)` para soportar el indicador de privacidad y el corte de emergencia (*1-Tap Emergency Cut*).

### 2.3 Modales de Sistema (`SystemModalCoordinator`)
- Centraliza los modales en `lv_layer_top()` arbitrando por `ModalPriority` (`Normal`, `High`, `Critical`), cerrando el teclado virtual activo y restaurando el foco `lv_group` al cerrar.

### 2.4 Estructura de Apps (`apps/main/`)
- Cada app nativa vive en `apps/main/<nombre>/` con su `app.hpp`, `lang.hpp` (i18n desacoplada), `icon.hpp`/`icon.bin` y vistas propias.
- El registro en `AppRegistry` es automático mediante `gen_apps` (`apps/generated/apps_registry_gen.cpp`).
