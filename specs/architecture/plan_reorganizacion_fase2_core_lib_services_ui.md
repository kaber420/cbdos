# Plan de Reorganización — Fase 2: `core/lib/`, `core/src/services/` y `core/src/ui/desktop/`

**Parte de:** [plan_maestro_reorganizacion_os_cbdos.md](./plan_maestro_reorganizacion_os_cbdos.md)  
**Fecha:** 2026-12-29  
**Riesgo:** Medio (rutas de include y build systems en `core/` y `bsp/`)  
**Estado:** Completada y verificada (ESP32-P4, ESP32-P4 v3 + flash JC1060P470, ESP32-S3)

---

## 1. Objetivo de la Fase 2

Ordenar el interior del Sistema Operativo (`core/`) **sin mover todavía las aplicaciones**, de modo que:
- Las librerías C externas vivan aisladas en `core/lib/`.
- Los motores y demonios del SO vivan agrupados en `core/src/services/`.
- El escritorio base del SO se separe en `core/src/ui/desktop/`.
- Se eliminen los `#include` relativos frágiles desde `bsp/` hacia `core/src/`.

---

## 2. Paso 2.0 — Respaldo Incremental Obligatorio

Ejecutar snapshot incremental con `rsync` hacia `~/Documentos/proyectos/respaldos/cbdos/` antes de iniciar los `git mv`.

---

## 3. Paso 2.1 — Extracción de Librerías C Externas a `core/lib/`

| Origen | Destino |
| :--- | :--- |
| `core/src/lua/liblua/` | `core/lib/liblua/` |
| `core/src/lua/cJSON.c` y `cJSON.h` | `core/lib/cjson/cJSON.c` y `core/lib/cjson/cJSON.h` |
| `core/src/audio/libhelix/` | `core/lib/libhelix/` |
| `core/src/tts/picotts/` | `core/lib/picotts/` |
| `core/src/terminal/libvterm/` | `core/lib/libvterm/` |
| `core/src/security/kerberos/tinycbor/` | `core/lib/tinycbor/` |

> **Pitfall en `platformio.ini` (entorno `[env:lua]`):** líneas 209 y 218 apuntan a `symlink://../../core/src/lua/liblua` y `-I ../../core/src/lua/liblua`. Actualizar ambos a `../../core/lib/liblua`.

---

## 4. Paso 2.2 — Organización de `core/src/system/` y `core/src/services/`

### En `core/src/system/`
- `git mv core/src/time/TimeManager.cpp core/src/system/TimeManager.cpp` (y eliminar `core/src/time/` vacía).

### En `core/src/services/`

| Origen | Destino | Notas |
| :--- | :--- | :--- |
| `core/src/audio/` (sin `libhelix`) | `core/src/services/audio/` | `AudioPlayer`, `RadioManager`, `WavRecorder`, `minimp3.h` (`Id3Metadata` se evalúa en Fase 4A) |
| `core/src/tts/` (sin `picotts`) | `core/src/services/tts/` | `PicoTTSService` |
| `core/src/network/` | `core/src/services/network/` | Excepto `BleCompanyDatabase` → `services/ble/` y `RestProberService`/`CollectionImporter` (que se mueven a `apps/main/restprober/` en Fase 4B) |
| `core/src/ble/` | `core/src/services/ble/` | `BleAdapter`, `BleTransmitter`, `BlePayloadRegistry` + `BleCompanyDatabase` |
| `core/src/mesh/MeshEngine.cpp` | `core/src/services/mesh/MeshEngine.cpp` | Motor de malla |
| `core/src/tlv/` | `core/src/services/mesh/tlv/` | `mesh_header`, `tlv_dictionary`, `tlv_parser` |
| `core/src/meshcore/` | `core/src/services/mesh/meshcore/` | `meshcore_client`, `meshcore_store` |
| `core/src/security/` (sin `tinycbor`) | `core/src/services/security/` | `LockService`, `VaultService`, `BleShield`, `WifiShield`, `WifiStrike`, `wifi/`, `kerberos/` |
| `core/src/hid/` | `core/src/services/hid/` | `HidManager`, `DuckyInterpreter` |
| `core/src/lua/` (sin `liblua`, `cJSON`) | `core/src/services/lua/` | `LuaEngine`, `LuaBridge`, `LuaRunner`, `LuappManager`, `bindings/` |
| `core/src/sdr/` | `core/src/services/sdr/` | `esp_sdr_client`, `sdr_dsp_engine`, `sdr_cli` |
| `core/src/cartridge/` | `core/src/services/cartridge/` | `CartridgeManager` |

> **Nota sobre `core/src/network/AirOSClient.cpp`:** verificar en Fase 4B si lo consume algún script Lua o CLI; si es exclusivo de `Omniwisp`, podrá pasar a `apps/main/omniwisp/`.  
> **Nota sobre `core/src/terminal/`:** los adaptadores `SerialStreamAdapter` y `SshStreamAdapter` se dejan temporalmente aquí y pasan a `apps/main/terminal/` en Fase 4B.  
> **Nota sobre `core/src/kvm/`:** se conserva intacto hasta la Fase 3 (donde se mueve completo a `apps/debug/kvm_client/`).

---

## 5. Paso 2.3 — Separación del Escritorio del SO en `core/src/ui/desktop/`

Mover los archivos del escritorio y shell visual base:

| Origen | Destino |
| :--- | :--- |
| `core/src/ui/views/BaseView.hpp` | `core/src/ui/desktop/BaseView.hpp` |
| `core/src/ui/views/DashboardView.cpp/.hpp` | `core/src/ui/desktop/DashboardView.cpp/.hpp` |
| `core/src/ui/views/AppDrawerView.cpp/.hpp` | `core/src/ui/desktop/AppDrawerView.cpp/.hpp` |
| `core/src/ui/ShellLayoutManager.cpp/.hpp` | `core/src/ui/desktop/ShellLayoutManager.cpp/.hpp` |
| `core/src/ui/WallpaperManager.cpp/.h` | `core/src/ui/desktop/WallpaperManager.cpp/.h` |

> **Iconos del sistema:** `core/src/ui/assets/` puede renombrarse a `core/src/ui/icons/` en este paso (o esperar a Fase 5 al extraer los iconos propios de cada app).

---

## 6. Paso 2.4 — Eliminación de Includes Relativos Frágiles y Actualización de Build Systems

### Pitfall Crítico Detectado en Auditoría (`bsp/` → `core/src/`)
Los siguientes 3 archivos del BSP incluyen directamente una cabecera interna de `core/src/`:
- `bsp/esp32_p4_jc4880/hal/LVGL_Port.cpp:6`: `#include "../../core/src/lua/LuaBridge.hpp"`
- `bsp/esp32_p4_v3/hal/LVGL_Port.cpp:6`: `#include "../../core/src/lua/LuaBridge.hpp"`
- `bsp/esp32_s3_jc3248/src/main.cpp:23`: `#include "../../core/src/lua/LuaBridge.hpp"`

**Solución:** exponer un header público limpio en `core/include/cbdos/lua_bridge.hpp` (o mover la declaración pública de `LuaBridge.hpp` allí) y actualizar esos 3 archivos a `#include "cbdos/lua_bridge.hpp"`. Así ningún BSP vuelve a romper si cambia la estructura interna de `core/src/`.

### Build Systems a Actualizar en Paralelo
1. **`core/CMakeLists.txt`:**
   - Actualizar `HELIX_SRCS`, `LUA_SRCS`, `PICOTTS_SRCS` a `lib/...` y `src/services/lua/bindings/`.
   - Actualizar todas las rutas de `CORE_SRCS` y `INCLUDE_DIRS`.
2. **`core/library.json`:**
   - Actualizar `build.flags` (`-I lib/...`, `-I src/services/...`, `-I src/ui/desktop`).
3. **`bsp/esp32_s3_jc3248/platformio.ini`:**
   - Actualizar todos los `-I ../../core/src/...` movidos y los dos puntos de `liblua` en `[env:lua]`.
4. **Includes internos en `core/src/`:**
   - Actualizar rutas relativas como `../../network/LanScannerService.hpp`, `../views/BaseView.hpp`, etc.

---

## 7. Criterios de Verificación de la Fase 2

1. `core/lib/` contiene las 6 librerías externas (`liblua`, `cjson`, `libhelix`, `picotts`, `libvterm`, `tinycbor`).
2. `grep -rn "\.\./\.\./core/src/" bsp/` devuelve **0 resultados**.
3. `core/src/services/` contiene los subsistemas compartidos del SO y `core/src/ui/desktop/` contiene `BaseView`, `DashboardView`, `AppDrawerView`, `ShellLayoutManager`, `WallpaperManager`.
4. Con autorización explícita del usuario para compilar: compilación limpia en **ESP32-P4** (`esp32_p4_jc4880` / `esp32_p4_v3`) y **ESP32-S3** (`esp32_s3_jc3248`), incluyendo el perfil `RED` si aplica.
