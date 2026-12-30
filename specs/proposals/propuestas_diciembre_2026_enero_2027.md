# Propuestas Técnicas CBDos — Diciembre 2026 / Enero 2027

**Fecha:** 30 de diciembre de 2026  
**Horizonte:** Diciembre 2026 – Enero 2027  
**Estado:** Backlog de Propuestas / En Revisión (sin cambios de código aún)  

### Principios rectores de CBDos
- **LVGL v9.5 estricto:** sin APIs obsoletas de v8.
- **Sistema reactivo / cero polling innecesario:** eventos, callbacks y flags dirty drenados en el hilo LVGL.
- **Arranque Offline-First:** ningún servicio de red obligatorio al inicio.
- **CDT como fuente de verdad de hardware:** `bsp/boards/*.json` (`cdtc.py`); nada de autodetecciones con `sleep_ms` ni capacidades hardcodeadas.
- **Multi-target ESP32-S3 y ESP32-P4**, preservando los 3 layouts de `HeaderBar` (`TopBar`, `SideBarDocked`, `SideBarOverlay`).

---

## 1. Sistema de Avisos e Interrupciones Unificado (Toast + Notificaciones + Modales)

El objetivo no es solo añadir una campana de notificaciones, sino **centralizar en un único coordinador** las tres formas de interrupción/aviso del sistema para que no se pisen overlays ni cada servicio invente el suyo:

1. **Toasts efímeros**
   - Reutilizan directamente `UIManager::showNotification()` ([UIManager.cpp](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/UIManager.cpp#L762-L802)) para feedback inmediato de 2.5–3 s (ej. `"Bluetooth apagado"`, `"Guardado"`).
2. **Notificaciones persistentes**
   - Cola acotada en RAM (`MAX_NOTIFICATIONS = 16–20`), deduplicación por `id` (actualización in-place sin spamear), prioridad (`Low`, `Normal`, `High`, `Critical`).
   - Drenado thread-safe por flag dirty en `UIManager::update()` (sin timers de polling).
   - Indicador `LV_SYMBOL_BELL` en `HeaderBar` (oculto si el contador es 0) y lista de tarjetas clicables + `"Limpiar todo"` en `QuickSettingsPanel`.
   - Opcionalmente cada notificación puede disparar un toast inmediato al llegar reutilizando `showNotification()`.
   - Persistencia en almacenamiento desactivada por defecto para proteger la flash (si se activa, *debounce* de 500 ms en altas y escritura inmediata en bajas).
3. **Modales interactivos de sistema (ej. FIDO2 / Kerberos)**
   - Arbitraje por prioridad/cola para confirmaciones críticas que requieren respuesta del usuario (autorización FIDO2, alertas/prompts de Kerberos, permisos sensibles).
   - Garantiza un único punto de control para bloqueo de entrada, foco de teclado y restauración de la vista activa al cerrar.
4. **Gestor de Permisos por Capacidad y evolución `Settings` → `Control Panel`**
   - Permisos por capacidad lógica (`CAMERA`, `MICROPHONE`, `HID`, `RED`, `JP1`) evaluados en la entrada de servicios/bindings (especialmente para `.luapp`), **separados** del arbitraje de buses físicos en el HAL (`I2cMasterBus`, `BackpackManager`, CDT `jp1_allowed`).
   - Indicador activo de privacidad en `HeaderBar` mientras cámara o micrófono estén en uso real.
   - Panel de gestión/revocación de permisos por app (y posible *kill-switch* global de cámara/micrófono por software) integrado en `apps/settings/`, evolucionando/renombrando `Settings` a **Control Panel** en lugar de duplicar otra app.

---

## 2. Gestión de Carga, Reposo y Recursos UI

1. **Pausa de timers en reposo de pantalla**
   - Suscribir `HeaderBar` a cambios de estado de `PowerManager` ([PowerManager.hpp](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/system/PowerManager.hpp)).
   - Al entrar en `ScreenOff` / `LightSleep` (o futuro `WarmSleep` de [proposal_power_manager_active_idle_and_global_inactivity.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/proposals/proposal_power_manager_active_idle_and_global_inactivity.md)), pausar `m_timer` con `lv_timer_pause()` y cerrar `SideBarOverlay` si estaba abierto.
   - Al despertar, `lv_timer_resume()` + `update()` inmediato para mostrar hora y conectividad frescas al instante.
   - Seguridad de hilos vía `std::atomic` drenado en `UIManager::update()`.
2. **Pausa y liberación de animaciones de fondo bajo demanda**
   - Permitir que una app pesada solicite al shell **pausar o liberar animaciones/efectos de fondo** (no solo durante reposo de pantalla) para bajar carga de CPU y recuperar RAM mientras la app está en primer plano.
   - Al salir de la app, el shell restaura las animaciones normalmente.
3. **Wake locks por app/tarea en `PowerManager`**
   - API tipo `acquireWakeLock(id)` / `releaseWakeLock(id)` (conjunto activo) para que operaciones como escaneo Wi-Fi/BLE, terminal SSH, descarga o reproducción de audio impidan que el sistema atenúe o apague la pantalla a mitad de uso, sin tocar el timeout global del usuario.
4. *(Opcional)* **Separación de `userBrightness` vs override de energía**
   - Evitar que `Dimmed` / `ScreenOff` pisen el brillo real del usuario si algún módulo consulta `getBrightness()` o persiste configuración durante el reposo.
5. **(Prioridad Alta) Task Manager FreeRTOS + Gestor Cooperativo de Daemons (`ServiceManager`)**
   - **Monitor FreeRTOS (solo lectura):** usar `uxTaskGetSystemState()` (`CONFIG_FREERTOS_USE_TRACE_FACILITY`, `CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS`) para mostrar nombre de tarea, Core (0/1), prioridad, estado, % CPU y stack libre mínimo (*high-water mark*), junto con RAM interna vs PSRAM (`heap_caps_get_free_size` / `largest_free_block`). Prohibido usar `vTaskDelete()` arbitrario sobre tareas del sistema/kernel.
   - **Gestor de Daemons (`ServiceManager` + `IService`):** registro central de los servicios de fondo de CBDos (`BleShieldService`, `WifiShieldService`, `NeighborDiscoveryService`, `MeshEngine`, `PicoTTSService`, etc.) con `name()`, `isRunning()`, `start()` y `stop()`/`shutdown()` para iniciarlos/detenerlos de forma limpia y segura desde el Task Manager o `Control Panel`.
6. **LP-Core Supervisor en ESP32-P4 (Watchdog inteligente, Panic Log, Alivio de Sobrecarga y Wake Cron)**
   - **Bloque compartido en LP-SRAM (32 KB):** los HP-Cores actualizan *heartbeat* y tiempo de frame de LVGL, RAM interna libre (`largestFreeBlock`), `lastAppId`, último *breadcrumb* y máscara de servicios activos. Comunicación bidireccional por IRQ y *ring buffer* en LP-SRAM (el LP-Core no accede a PSRAM; los HP-Cores drenan los datos hacia PSRAM/SD/LVGL).
   - **Alivio progresivo de sobrecarga en 3 niveles (LP-Core árbitro + `ServiceManager` ejecutor):**
     - **Nivel 1 (`PRESSURE_WARN`):** si los frames de LVGL se alargan o baja la RAM interna, el LP-Core envía IRQ suave → el HP-Core pausa animaciones de fondo y baja el refresco de vistas secundarias.
     - **Nivel 2 (`PRESSURE_CRITICAL`):** si persiste la presión, envía IRQ crítica → `ServiceManager` detiene limpiamente daemons no esenciales (escáneres pasivos, discovery, TTS) para recuperar RAM/CPU antes de OOM/crash y notifica al usuario.
     - **Nivel 3 (`HP_HANG`):** si el HP-Core no responde a las IRQs, guarda el *panic log* en LP-SRAM y ejecuta reset limpio. Al arrancar, CBDos vuelca el *panic log* a la SD y puede restaurar la última app con guardia **anti-bootloop** (si crashea 2 veces seguidas).
   - **Wake Cron / Scheduler de bajo consumo:** tabla ligera de tareas programadas que corre durante *Light/Deep Sleep* para despertar el P4 solo cuando toca ejecutar una acción (alineado con [proposal_lightweight_cron_short_id_launcher.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/proposals/proposal_lightweight_cron_short_id_launcher.md)).
   - **Micro-worker de E/S lenta:** muestreo de batería (`bat_adc`), botones físicos y escucha en `LP-UART` / `LP-I2C` sin cargar a FreeRTOS/LVGL.
   - *Matiz técnico:* el LP-Core no puede matar tareas ni reiniciar aisladamente LVGL/servicios dentro de FreeRTOS si un HP-Core quedó bloqueado en un mutex; en tiempo real coordina recortes vía IRQ con `ServiceManager`, y ante cuelgue total aplica reset limpio preservando el contexto en LP-SRAM.

---

## 3. Navegación, Foco de Teclado Físico y Entrada

1. **Guardado y restauración de foco (`lv_group`)**
   - **En `QuickSettingsPanel`**: guardar `s_prevFocused`, registrar controles en orden lógico en `lv_group_get_default()`, soportar `LV_KEY_ESC` para cerrar, y **remover/restaurar foco síncronamente antes** de `lv_obj_delete_async(panelObj)`.
   - **En el stack de vistas (`UIManager`)**: guardar el widget enfocado al hacer `pushView()` y restaurarlo al hacer `popView()` para navegación fluida con teclado físico.
2. **Portapapeles global (`Ctrl+C` / `Ctrl+V`)**
   - Buffer global de texto del SO; al pulsar `Ctrl+V` en un teclado físico, inyectar el texto en el `lv_textarea` enfocado en `lv_group_get_default()`. Útil para mover IPs, MACs, claves, URLs o comandos entre Terminal, RestProber, Wi-Fi y notas.
3. **Bordes táctiles limpios en `SideBarOverlay`**
   - Al desactivar gestos de borde (ej. en apps inmersivas), remover **tanto `HIDDEN` como `CLICKABLE`** para que el hit test no le robe toques a la app de fondo.
   - Evaluar *passthrough* de toque corto (`dx, dy < umbral`) hacia el widget real debajo mediante `lv_indev_search_obj()`.
4. **Multitouch capacitivo (GT911 en ESP32-P4)**
   - Soporte de gestos multitouch (pinch/zoom) aprovechable en vistas como `gallery` o `browser`.
   - Referencia conceptual: [multitouch.py](file:///home/kaber420/Documentos/proyectos/cbdos/references/MicroPythonOS/internal_filesystem/lib/mpos/ui/multitouch.py).
5. **Deuda propia de listas/scroll en CBDos**
   - Revisar y corregir internamente las listas existentes que no hacen scroll correctamente o limitan la interacción únicamente a los elementos visibles (sin copiar implementaciones externas).
6. *(Prioridad baja / útil para teclado físico)* **Buscador rápido / Paleta de comandos (`Ctrl+K` / `Ctrl+Space`)**
   - Modal/overlay efímero en `lv_layer_top()` (se crea al abrir y se destruye al cerrar) para buscar apps/archivos (`AppRegistry`) y ejecutar comandos rápidos del sistema con `↑`/`↓`, `Enter` y `Esc`, restaurando el foco `lv_group` al cerrar.

---

## 4. Hardware USB en ESP32-P4 (Hubs y MSCD)

Referencias técnicas externas: [ESP32_P4_Launcher `v0.54.0`](file:///home/kaber420/Documentos/proyectos/cbdos/references/ESP32_P4_Launcher).  
Relacionado en CBDos: [especificacion_hub_usb_multidispositivo_p4.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/architecture/especificacion_hub_usb_multidispositivo_p4.md), [proposal_virtual_usb_drive_and_video_player.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/proposals/proposal_virtual_usb_drive_and_video_player.md).

1. **USB Hubs — Préstamo dinámico de canales DWC2** ([hcd_dwc.c](file:///home/kaber420/Documentos/proyectos/cbdos/references/ESP32_P4_Launcher/components/usb/hcd_dwc.c))
   - Solo los pipes **Control** y **Bulk** piden canal hardware prestado mientras tienen URBs en cola y lo liberan al terminar.
   - Los pipes **Interrupt** e **Isochronous** (teclado, ratón, hubs) conservan canal fijo para no reescribir la *frame list* ni perder reportes.
   - Permite conectar a la vez por un solo puerto del P4 teclado físico + adaptador USB-Serial/MeshCore + pendrive USB.
2. **USB Hubs — Fallback High-Speed → Full-Speed** ([lx_input_usb.c](file:///home/kaber420/Documentos/proyectos/cbdos/references/ESP32_P4_Launcher/components/lx_input/lx_input_usb.c))
   - Con `USB_HOST_ENABLE_ENUM_FILTER_CALLBACK`, detectar hubs HS incompatibles, reiniciar el puerto en Full-Speed y sostener FS durante **3 s** para evitar bucles de re-enumeración.
3. **MSCD — USB Mass Storage Device** ([lx_msc.h](file:///home/kaber420/Documentos/proyectos/cbdos/references/ESP32_P4_Launcher/components/lx_usbd/lx_msc.h), [lx_msc.c](file:///home/kaber420/Documentos/proyectos/cbdos/references/ESP32_P4_Launcher/components/lx_usbd/lx_msc.c))
   - **Modo SD seguro:** distinguir *eject* real (`START STOP UNIT` con bit `eject`) vs *spin-down*, y monitorear actividad de escritura (`dirty`, `generation`, eventos del host) para proteger la FAT32.
   - **Modo Disco RAM volátil en PSRAM (`lx_msc_prepare_ram`):**
     - CBDos mantiene acceso a su propia microSD.
     - Buzón de intercambio efímero sin red (desaparece al desconectar/apagar).
     - Entrega segura desde **Vault** (descifrado solo en PSRAM, incluso `read_only = true`, sin tocar la microSD en claro).
     - Kit de rescate en campo (`read_only`) con scripts y utilidades.
4. *(Nota hardware)* **Switch opcional 440 MHz** en placas ESP32-P4 con revisión de silicio `v3.x`.

---

## 5. Nuevas Apps / Utilidades Exploratorias

1. **Lector EPUB ligero**
   - Lectura de libros/documentación `.epub` en C usando `miniz` (referencia: [apps/epub-reader](file:///home/kaber420/Documentos/proyectos/cbdos/references/ESP32_P4_Launcher/apps/epub-reader)).
2. **Desacoplamiento `Intent` / `ForResult`**
   - Contrato ligero para abrir vistas por acción/tipo de archivo y recibir resultados por callback (ej. selector de archivos, selector de red o escáner reutilizable desde cualquier app).

---

## 6. Descartado Explícitamente

- **Bluetooth Classic / A2DP / gamepads vía dongle USB externo:** innecesario en un cyberdeck portátil; el ESP32-C6 con BLE nativo es suficiente.
- **Doble panel o múltiples botones de unidades en `files`:** no escala cuando se conectan varias memorias vía hub USB.
- **Probe de backlight con `sleep_ms`:** el CDT (`bsp/boards/*.json`) es la fuente de verdad del hardware.
- **DevLink / streaming de PAPPs a PSRAM**, **port de emuladores/CD físico** y **parches propios de MicroPython** (`render_guard`, `task_manager`).
