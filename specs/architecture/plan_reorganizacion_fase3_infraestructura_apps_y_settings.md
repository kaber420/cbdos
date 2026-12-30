# Plan de Reorganización — Fase 3: Infraestructura de `apps/`, Desacoplamiento y Migración de `settings/`, `system/`, `debug/`

**Parte de:** [plan_maestro_reorganizacion_os_cbdos.md](./plan_maestro_reorganizacion_os_cbdos.md)  
**Fecha:** 2026-12-29  
**Riesgo:** Medio-Alto (contrato de `AppRegistry`, nuevo componente `apps/` y cero `#include` desde `core/` hacia `apps/`)  
**Estado:** Completada (validado en ESP32-P4 v3 jc1060p470 con flasheo, ESP32-P4 jc4880 y ESP32-S3 jc3248)

---

## 1. Objetivo de la Fase 3

Preparar el terreno arquitectónico para que **todas las aplicaciones puedan vivir en `apps/` en la raíz del repositorio** sin que `core/` tenga que incluir cabeceras de ninguna app, y realizar la primera tanda de migraciones (`settings/`, `system/` y `debug/`).

---

## 2. Paso 3.0 — Respaldo Incremental Obligatorio

Ejecutar snapshot incremental con `rsync` hacia `~/Documentos/proyectos/respaldos/cbdos/`.

---

## 3. Paso 3.1 — Evolución de `AppRegistry` para Cero `#include` Cruzados

Extender `core/src/ui/AppRegistry.hpp` y `AppRegistry.cpp`:

```cpp
struct AppDescriptor {
    std::string id;
    std::string title;
    AppOrigin origin = AppOrigin::SYSTEM_NATIVE;
    AppIconDescriptor icon;
    uint32_t accentColor = 0x3B82F6;
    bool visibleInDashboard = true;

    std::function<void()> launchAction;
    std::function<void(const std::string& arg)> launchWithArg; // Ruta, URL, host, sub-página ("radio")
    std::vector<std::string> handledExtensions;                // ej. {".mp3", ".wav"}
};
```

Nuevos métodos públicos en `AppRegistry`:
- `bool open(const std::string& id, const std::string& arg = "");`
  - Si `arg` no está vacío y existe `launchWithArg`, invoca `launchWithArg(arg)`.
  - Si no, invoca `launchAction()`.
- `bool openFile(const std::string& filePath);`
  - Extrae la extensión en minúsculas y despacha a la primera app cuyo `handledExtensions` coincida.

### Desacoplamiento inmediato dentro de `core/`
1. **`core/src/ui/UIManager.cpp`:** hoy incluye `TableHubKdsView.hpp` y `TableHubTabletopView.hpp` para arrancar la vista inicial. Reemplazar por lanzamiento vía `AppRegistry::getInstance().open("tablehub_kds")` / `open("tablehub_tabletop")`.
2. **`core/src/ui/components/QuickSettingsPanel.cpp`:** hoy incluye `../views/RadioConfigView.hpp`. Reemplazar por `AppRegistry::getInstance().open("settings", "radio")`.

Con esto, `core/` deja de depender de encabezados de `apps/` para abrir vistas.

---

## 4. Paso 3.2 — Componente `apps/` Dual-Target (ESP-IDF + PlatformIO)

Crear en la raíz `apps/`:
1. **`apps/CMakeLists.txt`:** componente ESP-IDF `apps` que registra los `.cpp` según los flags `CONFIG_CBDOS_*` / `CBDOS_FEATURE_*`, con `INCLUDE_DIRS "."` (un único `-I` raíz para no añadir un `-I` por cada app nueva) y `REQUIRES "core" "lvgl__lvgl"`.
2. **`apps/library.json`:** definición PlatformIO (`name: "cbdos-apps"`, `srcDir: "."`, `-I .`) filtrando `external/*` y respetando los mismos flags de perfil.
3. **Registro en los BSP:**
   - `bsp/esp32_p4_jc4880/CMakeLists.txt` y `bsp/esp32_p4_v3/CMakeLists.txt`: añadir `"${CMAKE_CURRENT_LIST_DIR}/../../apps"` a `EXTRA_COMPONENT_DIRS`.
   - `bsp/esp32_s3_jc3248/platformio.ini`: añadir `symlink://../../apps` en `lib_deps` y `-I ../../apps` en `build_flags`.

### Contrato Estándar de Cada Carpeta de App

```text
apps/<categoria>/<nombre>/
├── app.hpp          # Función inline/extern registerApp(AppRegistry&) con ID, icono, color, extensiones y launcher
├── lang.hpp         # Diccionario ES/EN autónomo (se completa en Fase 5)
├── icon.hpp         # Icono propio opcional (se mueve en Fase 5)
├── <Nombre>View.hpp
└── <Nombre>View.cpp
```

---

## 5. Paso 3.3 — Migración de `apps/settings/`, `apps/system/` y `apps/debug/`

### A. `apps/settings/` (Configuración del SO y sus 9 pantallas hijas)

| Origen | Destino |
| :--- | :--- |
| `core/src/ui/views/ConfigView.cpp/.hpp` | `apps/settings/ConfigView.cpp/.hpp` |
| `core/src/ui/views/ConfigView.h` | Verificar si es duplicado obsoleto; eliminar si nadie lo incluye |
| `core/src/ui/views/NetworkManagerView.cpp/.hpp` | `apps/settings/pages/NetworkManagerView.cpp/.hpp` |
| `core/src/ui/views/RadioConfigView.cpp/.hpp` | `apps/settings/pages/RadioConfigView.cpp/.hpp` |
| `core/src/ui/views/MeshConfigView.cpp/.hpp` | `apps/settings/pages/MeshConfigView.cpp/.hpp` |
| `core/src/ui/views/PowerConfigView.cpp/.hpp` | `apps/settings/pages/PowerConfigView.cpp/.hpp` |
| `core/src/ui/views/StorageConfigView.cpp/.hpp` | `apps/settings/pages/StorageConfigView.cpp/.hpp` |
| `core/src/ui/views/TimeConfigView.cpp/.hpp` | `apps/settings/pages/TimeConfigView.cpp/.hpp` |
| `core/src/ui/views/SecurityConfigView.cpp/.hpp` | `apps/settings/pages/SecurityConfigView.cpp/.hpp` |
| `core/src/ui/views/WallpaperConfigView.cpp/.hpp` | `apps/settings/pages/WallpaperConfigView.cpp/.hpp` |
| `core/src/ui/views/ShellConfigView.cpp/.hpp` | `apps/settings/pages/ShellConfigView.cpp/.hpp` |

- `apps/settings/app.hpp` conserva la política de bloqueo con `LockPinModal` cuando `LockPolicy::SettingsOnly` está activo, y soporta `launchWithArg("radio")` (usado por `QuickSettingsPanel`).

### B. `apps/system/` (Motores / lanzadores internos del SO)

| Origen | Destino |
| :--- | :--- |
| `core/src/ui/views/LuaRunnerView.cpp/.hpp` | `apps/system/lua_runner/LuaRunnerView.cpp/.hpp` |
| `core/src/ui/views/LuappView.cpp/.hpp` | `apps/system/lua_runner/LuappView.cpp/.hpp` |
| `core/src/ui/views/CartridgeView.cpp/.hpp` | `apps/system/cartridge/CartridgeView.cpp/.hpp` |

### C. `apps/debug/` (Vistas de prueba / experimentales)

| Origen | Destino |
| :--- | :--- |
| `core/src/ui/views/LottieTestView.cpp/.hpp` | `apps/debug/lottie_test/LottieTestView.cpp/.hpp` |
| `core/src/ui/views/LandscapeTestView.cpp/.hpp` | `apps/debug/landscape_test/LandscapeTestView.cpp/.hpp` |
| `core/src/kvm/` (completo) | `apps/debug/kvm_client/` *(conservado inactivo bajo `CONFIG_CBDOS_ENABLE_KVM`)* |

> **Pitfall de enlace estático en ESP32:** no usar constructores estáticos globales para auto-registro (el linker descarta `.o` no referenciados de `libapps.a`). En Fases 3 y 4 cada app expone su función `registerApp(AppRegistry&)` invocada explícitamente; en la Fase 5 `tools/gen_apps.py` automatizará esa lista.

---

## 6. Criterios de Verificación de la Fase 3

1. `apps/CMakeLists.txt` y `apps/library.json` creados y enlazados en P4 y S3.
2. `AppRegistry` soporta `open(id, arg)` y `openFile(path)` con `handledExtensions`.
3. `QuickSettingsPanel.cpp` ya no incluye `RadioConfigView.hpp`.
4. `settings/`, `system/` y `debug/` compilables y sin `ConfigView.h` duplicado (si se confirmó obsoleto).
5. Con autorización explícita del usuario para compilar: build limpio en **ESP32-P4** y **ESP32-S3**.
