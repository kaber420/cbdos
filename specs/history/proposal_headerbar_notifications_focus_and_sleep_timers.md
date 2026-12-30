# Propuesta Técnica: Mejoras de `HeaderBar` y `QuickSettingsPanel` (Notificaciones Reactivas, Foco `lv_group` y Pausa de Timers)

**Fecha:** 30 de diciembre de 2026  
**Estado:** Propuesta Técnica / Lista para Implementación por Fases  
**Categoría:** Arquitectura Core / UI LVGL v9.5 / Energía y Accesibilidad por Teclado  
**Inspiración de referencia:** MicroPythonOS ([topmenu.py](file:///home/kaber420/Documentos/proyectos/cbdos/references/MicroPythonOS/internal_filesystem/lib/mpos/ui/topmenu.py), [notification_manager.py](file:///home/kaber420/Documentos/proyectos/cbdos/references/MicroPythonOS/internal_filesystem/lib/mpos/notification_manager.py))

---

## 1. Resumen Ejecutivo y Contexto

A partir de la comparativa entre el subsistema `topmenu` / `notification_bar` de MicroPythonOS y la dupla `HeaderBar` + `QuickSettingsPanel` de CBDos, se documentan **tres mejoras puntuales de alto valor** que encajan de forma natural en la arquitectura actual sin comprometer:

- **LVGL v9.5 estricto** (sin APIs heredadas de v8).
- **Sistema reactivo / cero polling innecesario** (eventos, callbacks y flags dirty).
- **Arranque Offline-First** (ningún servicio de red requerido al iniciar).
- **Multi-target ESP32-S3 y ESP32-P4**, preservando los 3 layouts adaptativos de `HeaderBar` (`TopBar`, `SideBarDocked` y `SideBarOverlay`).

### Referencias cruzadas en CBDos
- [HeaderBar.hpp](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/components/HeaderBar.hpp) y [HeaderBar.cpp](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/components/HeaderBar.cpp)
- [QuickSettingsPanel.hpp](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/components/QuickSettingsPanel.hpp) y [QuickSettingsPanel.cpp](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/components/QuickSettingsPanel.cpp)
- [UIManager.hpp](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/UIManager.hpp)
- [PowerManager.hpp](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/system/PowerManager.hpp)
- [proposal_power_manager_active_idle_and_global_inactivity.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/proposals/proposal_power_manager_active_idle_and_global_inactivity.md)
- [especificacion_sidebar_y_topbar_adaptativa.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/architecture/especificacion_sidebar_y_topbar_adaptativa.md)

---

## 2. Punto 1 — `NotificationManager` Reactivo + Indicador en `HeaderBar` + Lista en `QuickSettingsPanel`

### Problema actual
`UIManager::showNotification()` y `UIManager::showToast()` únicamente muestran toasts efímeros de 2.5–3 s. Eventos relevantes emitidos por servicios de fondo (`BleShieldService`, mensajes Mesh, eventos USB/SD o alertas críticas de sistema) se pierden si el usuario no estaba mirando la pantalla en ese instante.

### Diseño propuesto
Introducir un gestor ligero (`cbdos::system::NotificationManager` o `cbdos::ui::NotificationService`) inspirado en [notification_manager.py](file:///home/kaber420/Documentos/proyectos/cbdos/references/MicroPythonOS/internal_filesystem/lib/mpos/notification_manager.py), adaptado a C++ embebido y thread-safe con FreeRTOS.

#### A. Modelo de datos (`NotificationItem`)
```cpp
enum class NotificationPriority : uint8_t {
    Low = 0,
    Normal = 1,
    High = 2,
    Critical = 3
};

struct NotificationItem {
    std::string id;                // Clave única para deduplicar / actualizar in-place
    std::string title;
    std::string text;
    std::string symbol;            // ej. LV_SYMBOL_WARNING, LV_SYMBOL_WIFI, LV_SYMBOL_BLUETOOTH
    std::string iconSource;        // Opcional: ID de SystemIcons (ARGB8888)
    NotificationPriority priority = NotificationPriority::Normal;
    uint32_t timestampEpoch = 0;
    bool autoCancel = true;

    // Acción declarativa (segura para serialización) o callback directo
    std::string appId;             // ej. "config", "ble_shield", "mesh"
    std::string subRoute;          // ej. "radio"
    std::function<void()> onClick = nullptr;
};
```

- **Límite fijo en RAM:** `MAX_NOTIFICATIONS = 16` (o `20`), ordenadas por `(priority desc, timestampEpoch desc)` para evitar crecimiento no acotado y fragmentación de heap en ESP32-S3.
- **Deduplicación in-place:** Si `notify()` recibe un `id` ya existente, actualiza contenido y timestamp en lugar de duplicar tarjetas ni spamear la cola.

#### B. Reactividad pura y seguridad de hilos (cero polling)
- El gestor expone `registerListener(cb)` / `unregisterListener(token)`.
- Si `notify()` o `cancel()` se invoca desde una tarea de fondo (red, BLE, USB, FreeRTOS), el gestor actualiza su cola protegida por mutex y marca un flag atómico (`m_notificationsDirty = true`).
- `UIManager::update()` drena ese flag **dentro del hilo/lock de LVGL** y notifica a `HeaderBar` y a `QuickSettingsPanel` (si está abierto).

```mermaid
flowchart LR
    S["Servicios (BLE / Mesh / USB / Sistema)"] -->|"notify(item)"| NM["NotificationManager (cola acotada + mutex)"]
    NM -->|"flag dirty (thread-safe)"| UIM["UIManager::update() (hilo LVGL)"]
    UIM -->|"updateNotificationIndicator()"| HB["HeaderBar (LV_SYMBOL_BELL + badge/color)"]
    UIM -->|"refreshNotifications()"| QSP["QuickSettingsPanel (lista de tarjetas clicables)"]
    QSP -->|"click / clearAll"| NM
```

#### C. Persistencia opcional (decisión configurable)
Inspirado en `_DEBOUNCE_MS = 500` ms de MicroPythonOS:
- **Por defecto:** puramente en **RAM** para proteger la vida útil de la flash SPI/NVS ante ráfagas de eventos.
- **Opcional (flag de configuración):** persistir en almacenamiento solo en **creación** y **eliminación** (nunca en actualizaciones del mismo `id`), usando *debounce* de 500 ms para altas y escritura inmediata para bajas.

#### D. Integración en UI
1. **`HeaderBar` (`m_rightBox`)**:
   - Añadir `m_labelNotif` (`LV_SYMBOL_BELL`) junto a los indicadores de red/BLE/teclado (tanto en `TopBar` como en el bloque inferior de `SideBarDocked` / `SideBarOverlay`).
   - Permanece **oculto** cuando el contador es `0`.
   - Cuando hay notificaciones, se muestra coloreado según la prioridad máxima activa (ej. ámbar para `High`, rojo para `Critical`, acento del tema para `Normal`).
2. **`QuickSettingsPanel`**:
   - Añadir una sección inferior **"Notificaciones (N)"** con botón **"Limpiar todo"**.
   - Cada tarjeta muestra icono/símbolo, título y texto truncado/envuelto. Al pulsarla:
     - Cierra `QuickSettingsPanel`.
     - Ejecuta `onClick` si existe o abre `AppRegistry::getInstance().open(appId, subRoute)`.
     - Elimina la notificación si `autoCancel == true`.

---

## 3. Punto 2 — Guardado y Restauración de Foco (`lv_group`) en `QuickSettingsPanel`

### Problema actual
`QuickSettingsPanel::toggle()` crea controles interactivos (`swWifi`, `swBle`, sliders de volumen y brillo, `ddRadio`, `btnOpenRadio`, `btnClose`) sobre `lv_layer_top()`, pero no manipula `lv_group_get_default()`. Cuando el usuario conecta un teclado físico (`cbdos::input::hasPhysicalKeyboard()`), el foco de navegación permanece en la vista de fondo o queda perdido al cerrar el panel.

### Diseño propuesto
Adoptar el patrón probado de `_pre_drawer_focused` y `_drawer_focusables` de [topmenu.py](file:///home/kaber420/Documentos/proyectos/cbdos/references/MicroPythonOS/internal_filesystem/lib/mpos/ui/topmenu.py):

#### Al abrir (`QuickSettingsPanel::toggle()`)
1. Obtener `lv_group_t* g = lv_group_get_default();`.
2. Guardar el foco previo: `s_prevFocused = g ? lv_group_get_focused(g) : nullptr;`.
3. Registrar en `s_panelFocusables` y añadir al grupo `g` los controles del panel en orden lógico:
   - `swWifi` → `swBle` → slider de Volumen → slider de Brillo → `ddRadio` → `btnOpenRadio` → `btnClose` → tarjetas de notificación (si existen).
4. Enfocar el primer control relevante mediante `lv_group_focus_obj(...)`.
5. Atender la tecla `LV_KEY_ESC` en los controles del panel para invocar `QuickSettingsPanel::hide()`.

#### Al cerrar (`QuickSettingsPanel::hide()`)
1. Si `lv_group_t* g = lv_group_get_default();` existe, remover cada widget en `s_panelFocusables` verificando `lv_obj_is_valid(w)` con `lv_group_remove_obj(w)`.
2. Limpiar `s_panelFocusables.clear()`.
3. Si `s_prevFocused && lv_obj_is_valid(s_prevFocused)`, restaurar el foco con `lv_group_focus_obj(s_prevFocused)`.
4. Reiniciar `s_prevFocused = nullptr;`.

> **Consideración crítica de LVGL v9:** `QuickSettingsPanel::hide()` destruye el panel con `lv_obj_delete_async(panelObj)`. La remoción de `s_panelFocusables` del `lv_group` y la restauración de `s_prevFocused` deben ejecutarse **de forma síncrona antes** de llamar a `lv_obj_delete_async(panelObj)`, evitando punteros colgantes o saltos de foco erráticos durante el frame siguiente.

---

## 4. Punto 3 — Pausa Reactiva de `HeaderBar::m_timer` en Reposo de Pantalla

### Problema actual
`HeaderBar::m_timer` (15 s) continúa ejecutando `HeaderBar::update()` (consulta de reloj, Ethernet, Wi-Fi, estado BLE y teclado) incluso cuando `PowerManager` ha llevado el equipo a `PowerState::ScreenOff` / `LightSleep` (o el futuro `WarmSleep` de [proposal_power_manager_active_idle_and_global_inactivity.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/proposals/proposal_power_manager_active_idle_and_global_inactivity.md)). Esto genera ciclos de CPU e invalidaciones LVGL innecesarias mientras la pantalla está apagada.

### Diseño propuesto
Adoptar el patrón de `_on_screen_power_event` de [topmenu.py](file:///home/kaber420/Documentos/proyectos/cbdos/references/MicroPythonOS/internal_filesystem/lib/mpos/ui/topmenu.py):

1. **Bus mínimo de eventos en `cbdos::system::PowerManager`**:
   - Añadir suscripción de listeners (`addStateListener(PowerStateCallback)`) o notificación `onPowerStateChanged(PowerState oldState, PowerState newState)`.
2. **Control de timers en `HeaderBar`**:
   - Exponer `void setTimersPaused(bool paused);` usando API nativa de LVGL v9.5:
     - `lv_timer_pause(m_timer)` cuando `paused == true`.
     - `lv_timer_resume(m_timer)` cuando `paused == false`.
   - Al entrar en `ScreenOff` / `LightSleep` (o `WarmSleep`):
     - Pausar `m_timer`.
     - Cancelar `m_overlayAutoHideTimer` y cerrar `SideBarOverlay` si estaba desplegado.
   - Al regresar a `Active` (o a `Dimmed` desde `ScreenOff`):
     - Reanudar `m_timer`.
     - Ejecutar `update()` de inmediato para mostrar hora y conectividad frescas en el mismo instante en que enciende la pantalla.
3. **Seguridad de hilos**:
   - Si `turnOffScreen()` o `wakeUp()` pueden invocarse desde una tarea ajena al hilo LVGL (ej. ISR/CLI/radio), guardar el último estado en un `std::atomic<int>` (`m_pendingPowerState`) y drenarlo en `UIManager::update()` bajo el lock de LVGL.

---

## 5. Plan de Implementación por Fases y Verificación

Se recomienda implementar en orden ascendente de impacto para facilitar validación y aislamiento de regresiones:

1. **Fase A — Punto 3 (Pausa de timers en reposo):**
   - Impacto mínimo en `PowerManager` y `HeaderBar`.
   - Beneficio inmediato en eficiencia energética y cero invalidaciones con pantalla apagada.
2. **Fase B — Punto 2 (Foco `lv_group` en `QuickSettingsPanel`):**
   - Aislado dentro de `QuickSettingsPanel.cpp`.
   - Mejora directa para navegación con teclado físico (`ESC` + flechas/tab).
3. **Fase C — Punto 1 (`NotificationManager` + `HeaderBar` + `QuickSettingsPanel`):**
   - Nuevo componente core con API limpia, indicador en barra y tarjetas interactivas en el panel rápido.

### Checklist de verificación (ESP32-S3 y ESP32-P4)
- [ ] Compilación limpia multi-target (P4 con `idf.py build` y S3 con `pio run`) cuando el usuario lo solicite.
- [ ] **Fase A:** Verificar por consola/logs que `HeaderBar::update()` deja de dispararse tras `turnOffScreen()` y se ejecuta inmediatamente al `wakeUp()`, sin bloquear `SideBarOverlay`.
- [ ] **Fase B:** Con teclado físico, abrir `QuickSettingsPanel`, recorrer todos los controles, cerrar con `LV_KEY_ESC` y confirmar que el foco vuelve exactamente al widget previo de la app subyacente sin warnings de LVGL.
- [ ] **Fase C:** Inyectar notificaciones reales desde servicios (ej. cambio de estado Wi-Fi/BLE o evento SD/USB), comprobar deduplicación por `id`, límite de RAM, limpieza individual/`Limpiar todo`, y correcto renderizado en `TopBar`, `SideBarDocked` y `SideBarOverlay`.
