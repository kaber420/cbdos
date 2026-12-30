# Plan de Reorganización — Fase 4: Migración de las Apps Principales a `apps/main/`

**Parte de:** [plan_maestro_reorganizacion_os_cbdos.md](./plan_maestro_reorganizacion_os_cbdos.md)  
**Fecha:** 2026-12-29  
**Riesgo:** Medio-Alto (por volumen de archivos; mitigado dividiendo en **Sub-Fase 4A** y **Sub-Fase 4B**)  
**Estado:** Pendiente de aprobación (ejecutar tras cerrar Fase 3)

---

## 1. Objetivo de la Fase 4

Mover todas las aplicaciones principales de usuario desde `core/src/ui/views/` (y `core/src/apps/kerberos/`) hacia carpetas autocontenidas dentro de `apps/main/`, eliminando todos los `#include` cruzados entre apps mediante `AppRegistry::open()` / `openFile()`, y dejando vacías y eliminadas `core/src/ui/views/` y `core/src/apps/`.

---

## 2. Sub-Fase 4A — Archivos, Productividad, Multimedia y TableHub

### Paso 4A.0 — Respaldo Incremental Obligatorio
Ejecutar snapshot `rsync` en `~/Documentos/proyectos/respaldos/cbdos/`.

### Tabla de Migración (Sub-Fase 4A)

| App | Origen | Destino | Desacoplamiento / Notas |
| :--- | :--- | :--- | :--- |
| **files** | `core/src/ui/views/files/*` | `apps/main/files/` | Reemplazar los 5 `#include` directos (`GalleryView`, `TextEditorView`, `LuaRunnerView`, `MusicPlayerView`, `CartridgeView`) por `AppRegistry::getInstance().openFile(path)` / `open(...)` |
| **editor** | `core/src/ui/views/editor/*` | `apps/main/editor/` | Reemplazar `#include "LuaRunnerView.hpp"` por `AppRegistry::getInstance().open("lua", path)` |
| **music** | `core/src/ui/views/music/*` | `apps/main/music/` | Registrar `{".mp3", ".wav", ".aac"}`. *Verificar si `AudioPlayer` usa `Id3Metadata`; si solo lo usa la UI, mover `Id3Metadata.*` aquí* |
| **radio** | `core/src/ui/views/RadioView.*` + `core/src/ui/views/radio/*` | `apps/main/radio/` | Agrupar `RadioView` junto con sus 5 sub-vistas (`AddManual`, `Explore`, `Favorites`, `Modals`, `PlayerBar`) |
| **gallery** | `core/src/ui/views/GalleryListView.*` + `GalleryView.*` | `apps/main/gallery/` | Registrar `{".jpg", ".jpeg", ".png", ".bmp"}`. Ambas vistas juntas en su carpeta |
| **recorder** | `core/src/ui/views/AudioRecorderView.*` | `apps/main/recorder/` | Usa `core/src/services/audio/WavRecorder` |
| **utilities** | `core/src/ui/views/UtilitiesView.*` + `core/src/ui/views/utilities/*` | `apps/main/utilities/` | `CalculatorApp`, `StopwatchApp`, `PomodoroApp`, `TodoApp` dentro de `utilities/` |
| **tablehub** | `core/src/ui/views/tablehub/*` | `apps/main/tablehub/` | Desacoplado de `UIManager.cpp` en Fase 3; se activa solo con `CONFIG_CBDOS_PRODUCT_TABLEHUB` |

### Verificación de cierre 4A
- `grep -rn "View\.hpp" apps/main/files/ apps/main/editor/` solo devuelve sus propios headers.
- Actualizar `apps/CMakeLists.txt`, `core/CMakeLists.txt`, `core/library.json` y `platformio.ini`.
- Con autorización explícita del usuario para compilar: build limpio en **P4** y **S3**.

---

## 3. Sub-Fase 4B — Conectividad, Redes, Hardware y Seguridad RF

### Paso 4B.0 — Respaldo Incremental Obligatorio
Ejecutar snapshot `rsync` en `~/Documentos/proyectos/respaldos/cbdos/`.

### Tabla de Migración (Sub-Fase 4B)

| App | Origen | Destino | Desacoplamiento / Notas |
| :--- | :--- | :--- | :--- |
| **terminal** | `core/src/ui/views/TerminalView.*` + `core/src/terminal/*StreamAdapter.*` + `core/src/ui/modals/SshConnectModal.*` + `core/src/ui/components/terminal/*ControlBar.*` + `TerminalCommandBar.*` | `apps/main/terminal/` | `TerminalDisplay.*` pasa aquí si solo lo usa `TerminalView` (confirmar con `grep` antes de mover) |
| **flasher** | `core/src/ui/views/FlasherView.*` | `apps/main/flasher/` | Usa `cbdos/flasher.hpp` |
| **hid** | `core/src/ui/views/HidView.*` | `apps/main/hid/` | Usa `services/hid/` |
| **deck** | `core/src/ui/views/DeckView.*` | `apps/main/deck/` | MacroPad / Deck |
| **kerberos** | `core/src/apps/kerberos/KerberosView.*` | `apps/main/kerberos/` | `KerberosManager` y `KerberosPromptModal` **permanecen en `core/`** por ser servicio/modal global USB FIDO2 |
| **meshcore** | `core/src/ui/views/MeshCoreView.*` + `core/src/ui/views/meshcore/*` | `apps/main/meshcore/` | Vista + sus 5 sub-vistas y `MeshCoreCommon.hpp` (`meshcore_client`/`store` siguen en `core/src/services/mesh/meshcore/`) |
| **omniwisp** | `core/src/ui/views/omniwisp/*` | `apps/main/omniwisp/` | Vista + sub-vistas + modales. *Verificar si `AirOSClient` es exclusivo de OmniWISP antes de moverlo* |
| **restprober** | `core/src/ui/views/RestProberView.*` + `core/src/ui/views/restprober/*` + `core/src/services/network/RestProberService.*` + `CollectionImporter.*` | `apps/main/restprober/` | Lógica exclusiva de la app movida desde `core/` |
| **lan_recon** | `core/src/ui/views/LanReconView.*` | `apps/main/lan_recon/` | Reemplazar `#include "TerminalView.hpp"` y `"RestProberView.hpp"` por `AppRegistry::getInstance().open("terminal", ...)` y `open("restprober", ...)` |
| **tlv_browser** | `core/src/ui/views/TlvBrowserView.*` | `apps/main/tlv_browser/` | Navegador TLV |
| **wifi_shield** | `core/src/ui/views/WifiShieldView.*` | `apps/main/wifi_shield/` | Servicio sigue en `core/src/services/security/` |
| **ble_shield** | `core/src/ui/views/BleShieldView.*` | `apps/main/ble_shield/` | Servicio sigue en `core/src/services/security/` |
| **wifi_strike** | `core/src/ui/views/WifiStrikeView.*` | `apps/main/wifi_strike/` | Servicio sigue en `core/src/services/security/` |
| **ble_strike** | `core/src/ui/views/BleStrikeView.*` | `apps/main/ble_strike/` | Servicio sigue en `core/src/services/ble/` |
| **sdr** | `core/src/ui/views/SdrView.*` | `apps/main/sdr/` | Protegido por `CBDOS_FEATURE_SDR` |

### Paso Final de Limpieza (4B)
- Confirmar que están vacías y eliminar `core/src/ui/views/` y `core/src/apps/`.
- Confirmar que `core/src/ui/AppRegistry.cpp` ya no tiene ningún `#include` hacia vistas de apps (solo las llamadas de registro `registerApp` que en Fase 5 se generarán automáticamente).

---

## 4. Criterios de Verificación de la Fase 4

1. No existen `core/src/ui/views/` ni `core/src/apps/`.
2. `grep -rn "apps/main/" core/` devuelve **0 `#include`s a vistas de apps** (salvo la tabla central de registro hasta completar la Fase 5).
3. `grep -rnE "(GalleryView|TextEditorView|LuaRunnerView|MusicPlayerView|CartridgeView|TerminalView|RestProberView)\.hpp" apps/main/` solo encuentra las inclusiones propias dentro de cada app.
4. Con autorización explícita del usuario para compilar: build limpio dual-target (**ESP32-P4** y **ESP32-S3**), probando también el perfil `RED` si aplica.
