# Plan de Arquitectura e Implementación: Gestor de Permisos por Capacidad y Evolución `Settings` → `Control Panel`

**Documento:** `specs/architecture/plan_gestor_permisos_y_control_panel.md`  
**Fecha:** 30 de diciembre de 2026  
**Estado:** Implementado (Hito 2) — pendiente compilación y prueba en hardware  
**Dependencias ya implementadas:** [especificacion_notificaciones_modales_y_foco_lvgl.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/architecture/especificacion_notificaciones_modales_y_foco_lvgl.md) (`SystemModalCoordinator`, `NotificationCenter`, `m_focusStack`)  
**Relacionado:** [plan_subsistema_camara_permisos_y_privacidad.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/architecture/plan_subsistema_camara_permisos_y_privacidad.md)

---

## 1. Principios Rectores

1. **Un único gestor de permisos para todo CBDos:** en lugar de crear un almacenamiento exclusivo `cbdos_cam` para cámara, `PermissionManager` gestiona todas las capacidades lógicas sensibles (`Camera`, `Microphone`, `Hid`, `Network`, `Jp1`) bajo el namespace NVS `"cbdos_perm"`.
2. **Separación lógica vs física:** `PermissionManager` evalúa **autorización de uso por app/script**, mientras que el arbitraje físico de buses/pines (`I2cMasterBus`, `BackpackManager`, CDT `jp1_allowed`) sigue viviendo en el HAL.
3. **Zero-Trust para `.luapp` y scripts externos:** los scripts Lua (`CallerOrigin::LuaScript`) y orígenes externos **siempre** requieren confirmación por sesión (`Permitir 1 vez` / `Denegar`). Solo apps nativas (`CallerOrigin::SystemNative`) pueden persistir `Allow` / `Deny` cuando la política global de esa capacidad es `PerApp`.
4. **Montado sobre Hito 1:** las confirmaciones interactivas se despachan exclusivamente mediante `SystemModalCoordinator::getInstance().enqueue(...)` con `ModalPriority::High`.
5. **LVGL v9.5 estricto, cero polling innecesario, multi-target ESP32-P4 y ESP32-S3.**

---

## 2. Arquitectura de `PermissionManager` (Core)

**Archivos a crear:**
- `core/include/cbdos/permissions.hpp`
- `core/src/system/PermissionManager.cpp`

### 2.1. Tipos principales
```cpp
enum class Capability : uint8_t {
    Camera = 0,
    Microphone = 1,
    Hid = 2,
    Network = 3,
    Jp1 = 4,
    Count
};

enum class GlobalPolicy : uint8_t {
    AskEveryTime = 0,  // Por defecto: siempre pregunta
    PerApp = 1,        // Permite reglas Allow/Ask/Deny solo para SystemNative
    Blocked = 2        // Kill-switch global inmediato
};

enum class AppRule : uint8_t {
    Ask = 0,
    Allow = 1,
    Deny = 2
};

enum class CallerOrigin : uint8_t {
    SystemNative = 0,
    LuaScript = 1,
    External = 2
};

enum class GrantResult : uint8_t {
    Allowed = 0,
    Denied = 1,
    BlockedByPolicy = 2,
    Busy = 3
};

struct PermissionRequest {
    Capability capability = Capability::Camera;
    std::string appId;        // ej. "kerberos", "lua:scanner"
    std::string appName;      // ej. "Kerberos 2FA"
    CallerOrigin origin = CallerOrigin::SystemNative;
    std::string purpose;      // motivo en texto plano mostrado al usuario
    std::string scopeLabel;   // ej. "Solo lectura QR", "Acceso a imagen"
};
```

### 2.2. Persistencia NVS (`"cbdos_perm"`)
Usa `cbdos::persistence::IPersistenceBackend` (cero llamadas directas a `nvs_flash` en `core/`):
- Clave por política global: `gp_<cap_id>` (`uint8_t`, default `GlobalPolicy::AskEveryTime`).
- Clave por regla de app nativa: almacén compacto JSON/serializado o lista acotada por capacidad (`rules_<cap_id>`), evitando explotar claves NVS en nombres largos de app.
- Sin escritura en flash durante consultas de lectura ni sesiones temporales (`Permitir 1 vez`).

### 2.3. API de decisión y uso activo (privacidad)
- `void init();` — carga políticas y reglas desde `"cbdos_perm"`.
- `void requestAccess(const PermissionRequest& req, std::function<void(GrantResult)> onResult);`
  - Si `getGlobalPolicy(req.capability) == GlobalPolicy::Blocked` → resuelve inmediato con `BlockedByPolicy`.
  - Si `req.origin == CallerOrigin::SystemNative` y política `PerApp`:
    - `AppRule::Allow` → `Allowed`.
    - `AppRule::Deny` → `Denied`.
  - En cualquier otro caso (incluyendo **siempre** `LuaScript` y `External`) → encola `PermissionPromptModal` en `SystemModalCoordinator` (`ModalPriority::High`).
- **Uso activo y corte de emergencia (*1-Tap Emergency Cut*):**
  - `uint32_t beginActiveUsage(Capability cap, const std::string& appName, std::function<void()> onRevoke);`
  - `void endActiveUsage(uint32_t token);`
  - `void revokeActive(Capability cap);` / `void revokeAllActive();`
  - `bool isCapabilityInUse(Capability cap) const;`
  - Al cambiar una capacidad a `GlobalPolicy::Blocked` (kill-switch), invoca inmediatamente todos los `onRevoke` activos de esa capacidad.
  - Flag atómico `std::atomic<bool> m_privacyDirty` drenado en `UIManager::update()` para actualizar `HeaderBar` y píldora flotante.

---

## 3. `PermissionPromptModal`

**Archivos a crear:**
- `core/src/ui/modals/PermissionPromptModal.hpp`
- `core/src/ui/modals/PermissionPromptModal.cpp`

**Comportamiento:**
- No maneja `lv_layer_top()` directamente: construye un `SystemModalRequest` con `id = "perm_" + appId + "_" + capName` y `priority = ModalPriority::High`, enviándolo a `SystemModalCoordinator`.
- Muestra:
  - Capacidad solicitada (icono + nombre).
  - Nombre de la app y badge de origen (`[Nativa]` vs `[Script Lua]` vs `[Externo]`).
  - Motivo (`purpose`) y alcance (`scopeLabel`).
- Acciones:
  - **`Denegar`** (`Deny`).
  - **`Permitir 1 vez`** (`Allowed`, sin persistir).
  - **`Permitir siempre`** *(visible únicamente si `origin == SystemNative` y `globalPolicy == PerApp`)*.
- Registra los botones en `lv_group_get_default()` y los remueve síncronamente antes de llamar `onDone()`.

---

## 4. Indicador Ineludible de Privacidad (`HeaderBar` + Píldora Immersive)

- **`HeaderBar`** (`core/src/ui/components/HeaderBar.*`):
  - Añadir badges compactos `CAM` y `MIC` (ocultos cuando no están en uso; rojo/naranja de alta visibilidad cuando `isCapabilityInUse()` es true).
  - Tocar el badge llama `PermissionManager::getInstance().revokeActive(cap)` (*1-Tap Emergency Cut*) y dispara un toast vía `NotificationCenter` (`"Acceso a cámara cortado"`).
  - Compatible con `TopBar`, `SideBarDocked` y `SideBarOverlay`.
- **Píldora flotante en `ViewMode::Immersive`** (gestionada por `UIManager` en `lv_layer_top()`):
  - Cuando `HeaderBar` está oculto y `Camera` o `Microphone` están activos, muestra una píldora compacta `<appName> usando CAM/MIC` cuyo toque revoca el acceso de inmediato.

---

## 5. Evolución `Settings` → **Control Panel**

**Archivos a modificar/crear:**
- `apps/settings/lang.hpp` y `apps/settings/ConfigView.cpp`: actualizar título/etiqueta visible de `Settings` a **Control Panel** (manteniendo el `id` interno `"config"` para no romper lanzadores, rail ni accesos desde `QuickSettingsPanel`).
- `apps/settings/pages/PermissionsConfigView.hpp` y `apps/settings/pages/PermissionsConfigView.cpp`:
  - Tarjeta por capacidad (`Cámara`, `Micrófono`, `HID`, `Red`, `JP1`):
    - Selector de política global: `Preguntar siempre` / `Por aplicación` / `Bloqueado (Kill-Switch)`.
    - Estado en tiempo real si la capacidad está en uso activo + botón `Cortar ahora`.
  - Lista de reglas guardadas por app nativa con acciones rápidas para cambiar entre `Permitir` / `Preguntar` / `Denegar` o eliminar la regla.

---

## 6. Fases de Implementación (Orden para Sesión Limpia)

| Fase | Alcance | Archivos principales |
| :--- | :--- | :--- |
| **1** | Core `PermissionManager` + persistencia NVS `"cbdos_perm"` + registro de uso activo/revocación | `core/include/cbdos/permissions.hpp`, `core/src/system/PermissionManager.cpp`, `core/CMakeLists.txt` |
| **2** | `PermissionPromptModal` montado sobre `SystemModalCoordinator` | `core/src/ui/modals/PermissionPromptModal.*`, `core/CMakeLists.txt` |
| **3** | Indicadores de privacidad `CAM`/`MIC` (1-Tap Cut) en `HeaderBar` y drenado reactivo en `UIManager::update()` | `core/src/ui/components/HeaderBar.*`, `core/src/ui/UIManager.cpp` |
| **4** | Evolución `Settings` → `Control Panel` + `PermissionsConfigView` | `apps/settings/ConfigView.cpp`, `apps/settings/lang.hpp`, `apps/settings/pages/PermissionsConfigView.*`, `apps/CMakeLists.txt` (si aplica) |

---

## 7. Verificación de Integridad por SHA-256 para `.luapp` y Scripts Externos (Fase 5 — Planificado)

Para permitir en el futuro reglas persistentes sobre `.luapp` propias o confiables **sin sacrificar el modelo Zero-Trust**, cada permiso persistido quedará atado a la identidad criptográfica del código real y no solo al nombre de archivo:

1. **Cálculo de huella al cargar en RAM:**
   - Antes de ejecutar una `.luapp` o script externo, el cargador (`LuappManager` / `LuaRunner`) calcula el **SHA-256** del contenido cargado en RAM usando `mbedtls` acelerado por hardware (ya disponible en ESP32-P4 y ESP32-S3, sin dependencias nuevas).
   - Se expone un campo opcional `std::string contentHashHex;` en `PermissionRequest` y `std::string sha256Hex;` en `AppRuleEntry`.
2. **Evaluación de la regla:**
   - **Sin regla previa o modo estricto:** se mantiene el comportamiento actual (`Permitir 1 vez` / `Denegar`, muere al terminar la ejecución).
   - **Con regla persistida (`GlobalPolicy::PerApp`):** se compara el SHA-256 recién calculado contra el `sha256` guardado en NVS (`"cbdos_perm"`).
     - **Coincide:** permiso verificado válido; se concede sin volver a preguntar.
     - **No coincide (actualización o alteración en MicroSD):** el permiso previo se **invalida automáticamente** y `PermissionPromptModal` solicita re-autorización indicando `"Versión actualizada / código modificado"` junto con el *fingerprint* corto (ej. `a3f9c12e`).
3. **Renovación limpia al actualizar:**
   - Cuando el usuario autoriza la nueva versión, `PermissionManager` reemplaza la huella por el nuevo SHA-256, garantizando que el permiso permanente solo cubre el binario/script revisado.
4. **Visibilidad en Control Panel (`PermissionsConfigView`):**
   - Mostrar junto a cada regla el *fingerprint* corto del SHA-256 y un indicador de estado (`Verificado` vs `Pendiente de re-autorizar`).

---

## 8. Cableado Real de Consumidores (*Enforcement* — Hito 2.5 — Pendiente)

Para que las políticas de `PermissionManager` y los indicadores de privacidad tengan efecto real en el sistema, falta conectar los consumidores existentes:

| Capacidad | Consumidores a cablear | Comportamiento esperado |
| :--- | :--- | :--- |
| **`Microphone`** | `apps/main/recorder/AudioRecorderView.cpp`, `core/src/services/audio/WavRecorder.cpp` | Solicitar permiso antes de grabar; activar badge `MIC` con corte de emergencia que detenga `WavRecorder::stop()`. |
| **`Hid`** | `apps/main/hid/HidView.cpp`, `core/src/services/lua/bindings/LuaBindings_HID.cpp`, `LuaBindings_Ducky.cpp` | Validar `requestAccess(Capability::Hid)` antes de inyectar pulsaciones/DuckyScript; scripts Lua mueren al finalizar. |
| **`Network`** | `core/src/services/lua/bindings/LuaBindings_Network.cpp` | Validar permiso de red por sesión para scripts `.luapp`. |
| **`Jp1`** | `core/src/services/lua/bindings/LuaBindings_Hardware.cpp` | Validar permiso lógico JP1 antes de acceder a periféricos de expansión desde scripts. |

---

## 9. Integración Posterior con Cámara (Hito 3)

Una vez completado este Hito 2:
- `CameraBroker` ([plan_subsistema_camara_permisos_y_privacidad.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/architecture/plan_subsistema_camara_permisos_y_privacidad.md)) **NO** implementará su propia persistencia `cbdos_cam` ni su propio modal: llamará directamente a `PermissionManager::requestAccess()` (`Capability::Camera`) y `beginActiveUsage()`/`endActiveUsage()` dentro de `CameraSessionLease`.
