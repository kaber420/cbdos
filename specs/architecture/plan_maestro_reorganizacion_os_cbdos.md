# Plan Maestro: Reorganización Integral de CyBerDeck OS (Arquitectura de SO Real)

**Fecha:** 2026-12-29  
**Estado:** Borrador Formal — Pendiente de Aprobación del Usuario para Ejecutar Fase 1  
**Versión objetivo:** `v0.2.4-dev+`  
**Ubicación:** `specs/architecture/plan_maestro_reorganizacion_os_cbdos.md`

---

## 1. Objetivo y Visión

Transformar la estructura actual de CBDos (~19 carpetas en la raíz del repositorio y aplicaciones/vistas dispersas en 4 ubicaciones distintas) en una arquitectura limpia, predecible y mantenible propia de un **sistema operativo embebido real**:

- **6 carpetas raíz claras** (`core/`, `apps/`, `bsp/`, `tools/`, `specs/`, `extras/`), conservando `docs/` en la raíz únicamente por compatibilidad con GitHub Pages.
- **Separación estricta entre el SO (`core/`) y las aplicaciones (`apps/`):**
  - `core/` ofrece APIs públicas (`core/include/cbdos/`), librerías C externas (`core/lib/`), servicios/subsistemas en segundo plano (`core/src/services/`), núcleo del SO (`core/src/system/`) y escritorio base (`core/src/ui/`).
  - `apps/` reúne todas las aplicaciones clasificadas por su rol real en el SO (`main/`, `settings/`, `system/`, `debug/`, `external/`).
- **Aplicaciones autocontenidas y desacopladas:** cada app vive en su propia carpeta con su registro (`app.hpp`), diccionario de idioma local (`lang.hpp`), icono propio, vistas/sub-vistas y lógica exclusiva, comunicándose mediante `AppRegistry::open()` sin `#include` cruzados.

---

## 2. Árbol Objetivo Completo

```text
cbdos/
├── core/                         # Motor del Sistema Operativo (agnóstico a la placa)
│   ├── CMakeLists.txt
│   ├── library.json
│   ├── include/cbdos/            # APIs públicas del SO (usadas por bsp/ y apps/)
│   ├── lib/                      # Librerías C externas (liblua, cjson, libhelix, picotts, libvterm, tinycbor)
│   └── src/
│       ├── cbdos_core.cpp
│       ├── system/               # Núcleo: Config, Power, Time, storage, usb, uart, gpio, language, cli
│       ├── services/             # Subsistemas compartidos y demonios en segundo plano
│       │   ├── audio/            #   AudioPlayer, RadioManager, WavRecorder
│       │   ├── tts/              #   PicoTTSService
│       │   ├── network/          #   network, radio, socket, http, ssh, lan_recon, LanScanner, NeighborDiscovery, OuiDb
│       │   ├── ble/              #   BleAdapter, BleTransmitter, BlePayloadRegistry, BleCompanyDb
│       │   ├── mesh/             #   MeshEngine, tlv/, meshcore/
│       │   ├── security/         #   LockService, VaultService, BleShield, WifiShield, WifiStrike, wifi/, kerberos/
│       │   ├── hid/              #   HidManager, DuckyInterpreter
│       │   ├── lua/              #   LuaEngine, LuaBridge, LuaRunner, LuappManager, bindings/
│       │   ├── sdr/              #   esp_sdr_client, sdr_dsp_engine, sdr_cli
│       │   └── cartridge/        #   CartridgeManager
│       └── ui/                   # Interfaz base del SO (cero apps aquí)
│           ├── AppRegistry.*
│           ├── UIManager.*
│           ├── ThemeEngine.*
│           ├── UiMetrics.hpp
│           ├── desktop/          #   BaseView, DashboardView, AppDrawerView, ShellLayoutManager, WallpaperManager
│           ├── components/       #   HeaderBar, QuickSettingsPanel, AnimatedWallpaper, mascot/, wallpapers/
│           ├── modals/           #   Modales globales del SO (LockPin, StaffPin, Usb, Language, About, Diagnostics, KerberosPrompt, C6Flasher)
│           ├── themes/
│           ├── fonts/
│           └── icons/            #   Solo iconos del sistema operativo
│
├── apps/                         # Todas las aplicaciones (componente dual ESP-IDF + PlatformIO)
│   ├── CMakeLists.txt
│   ├── library.json
│   ├── main/                     # Apps principales del usuario (1 carpeta = 1 app autocontenida)
│   │   ├── files/                #   FileManagerView + lang.hpp + app.hpp
│   │   ├── editor/               #   TextEditorView + lang.hpp + app.hpp
│   │   ├── music/                #   MusicPlayerView + lang.hpp + app.hpp (+ Id3Metadata)
│   │   ├── radio/                #   RadioView + 5 sub-vistas RadioView_*
│   │   ├── gallery/              #   GalleryListView + GalleryView
│   │   ├── recorder/             #   AudioRecorderView
│   │   ├── utilities/            #   UtilitiesView + Calculator, Stopwatch, Pomodoro, Todo
│   │   ├── terminal/             #   TerminalView + Serial/SshStreamAdapter + SshConnectModal + barras
│   │   ├── flasher/              #   FlasherView
│   │   ├── hid/                  #   HidView
│   │   ├── deck/                 #   DeckView
│   │   ├── kerberos/             #   KerberosView
│   │   ├── meshcore/             #   MeshCoreView + 5 sub-vistas + MeshCoreCommon
│   │   ├── omniwisp/             #   OmniwispView + sub-vistas y modales
│   │   ├── restprober/           #   RestProberView + 6 sub-vistas + RestProberService + CollectionImporter
│   │   ├── lan_recon/            #   LanReconView
│   │   ├── tlv_browser/          #   TlvBrowserView
│   │   ├── wifi_shield/          #   WifiShieldView
│   │   ├── ble_shield/           #   BleShieldView
│   │   ├── wifi_strike/          #   WifiStrikeView
│   │   ├── ble_strike/           #   BleStrikeView
│   │   ├── sdr/                  #   SdrView
│   │   └── tablehub/             #   TableHubKdsView + TableHubTabletopView + lang.hpp
│   ├── settings/                 # Configuración del SO y sus sub-pantallas
│   │   ├── app.hpp
│   │   ├── lang.hpp
│   │   ├── ConfigView.*
│   │   └── pages/                #   NetworkManager, RadioConfig, MeshConfig, PowerConfig, StorageConfig, TimeConfig, SecurityConfig, WallpaperConfig, ShellConfig
│   ├── system/                   # Motores / lanzadores internos del SO
│   │   ├── lua_runner/           #   LuaRunnerView + LuappView
│   │   └── cartridge/            #   CartridgeView
│   ├── debug/                    # Vistas de prueba de desarrollo / experimentales
│   │   ├── lottie_test/          #   LottieTestView
│   │   ├── landscape_test/       #   LandscapeTestView
│   │   └── kvm_client/           #   KvmClientView + KvmClientService + KvmP4Decoder + KvmProto.h (inactivo por defecto)
│   └── external/                 # Apps dinámicas .luapp (se copian a MicroSD, no se compilan en C++)
│       ├── ubiquiti.luapp
│       └── roku_remote.luapp
│
├── bsp/                          # Soporte de hardware por placa física
│   ├── boards/                   #   jc1060p470.json, jc3248w535.json, jc4880p443.json
│   ├── panels/                   #   jd9165_jc1060_v2.h, st7701s_jc4880.h
│   ├── esp32_p4_jc4880/
│   ├── esp32_p4_v3/
│   ├── esp32_s3_jc3248/
│   └── esp32_c6_slave/
│
├── tools/                        # Herramientas del sistema, build, flash, gateway y generadores
│   ├── cdtc.py
│   ├── gen_apps.py               #   (Se incorpora en Fase 5)
│   ├── firmware/                 #   backup_flash.py, restore_backup.sh, release_firmware.sh, make_release_ini.py
│   ├── wallpapers/               #   convert_wallpapers.py, set_default_wallpaper.py
│   ├── design/
│   ├── meshcore_companion_vectors/
│   ├── mock_airos_server.py
│   └── tlvgl_gateway/
│
├── extras/                       # Recursos ajenos al código C++
│   ├── sdcard/                   #   lottie/, tts/, lua/, games/, payloads/
│   └── web/                      #   site/, manual/
│
├── docs/                         # Salida estática de Vite para GitHub Pages (se mantiene en raíz)
└── specs/                        # Fuente de la verdad técnica y planes
```

---

## 3. Regla Arquitectónica de Frontera: `core/` vs `apps/`

Para evitar dudas al ubicar un archivo nuevo, se aplica esta regla binaria:

### Se queda en `core/src/services/` o `core/src/system/` todo motor que cumpla **al menos una** de estas condiciones:
1. **Interactúa directamente con HAL / `bsp/`:** por ejemplo, `NeighborDiscoveryService` recibe su backend nativo desde `initNeighborDiscoveryP4()` / `initNeighborDiscoveryS3()`.
2. **Corre en segundo plano / demonio aunque se cierre la UI:** `AudioPlayer`, `RadioManager`, `KerberosManager` (CTAPHID/FIDO2), `MeshEngine`, `LockService`.
3. **Es consumido por `LuaBindings_*` o por la consola serie (`system_cli`):** `LanScannerService`, `HidManager`, `DuckyInterpreter`, `VaultService`, `http_client`, `ssh_client`, `sdr_cli`.
4. **Arbitra hardware compartido entre varias apps:** `WifiShieldService` y `WifiStrikeService` coordinan el radio Wi-Fi.

### Se mueve dentro de `apps/<categoria>/<app>/`:
- Toda vista (`*View.*`), sub-vista (`*_*.cpp`), modal exclusivo de la app, diccionario local (`lang.hpp`), descriptor de registro (`app.hpp`), icono propio y **controladores de negocio que solo usa esa única app**:
  - `RestProberService` + `CollectionImporter` → `apps/main/restprober/`
  - `SerialStreamAdapter` + `SshStreamAdapter` → `apps/main/terminal/`
  - `Id3Metadata` → `apps/main/music/` *(previa verificación de que `AudioPlayer` no dependa de él; si depende, permanece en `services/audio/`)*

> **Nota sobre perfiles (`FULL`, `RED`, `LITE`, `TABLEHUB`):** Cuando un flag `CBDOS_FEATURE_*` desactiva una función (ej. `CBDOS_FEATURE_SDR = 0`), tanto el servicio en `core/src/services/` como la app en `apps/main/` quedan excluidos de la compilación.

---

## 4. Protocolo de Seguridad Obligatorio Antes de Cada Fase

Cumpliendo la regla global **Zero Trust** del usuario:

1. **Snapshot físico incremental obligatorio antes de ejecutar cualquier fase:**
   ```bash
   DEST="$HOME/Documentos/proyectos/respaldos/cbdos"
   SNAP="$DEST/snap-$(date +%Y%m%d-%H%M%S)"
   mkdir -p "$DEST"
   if [ -L "$DEST/latest" ]; then
     rsync -a --delete --link-dest="$DEST/latest" \
       --exclude='node_modules/' --exclude='.venv/' --exclude='venv/' \
       --exclude='__pycache__/' --exclude='dist/' --exclude='build*/' \
       --exclude='.pio/' --exclude='managed_components/' --exclude='references/' \
       --exclude='scratch/' --exclude='*.bin' --exclude='*.elf' \
       --exclude='*.map' --exclude='*.zip' \
       /home/kaber420/Documentos/proyectos/cbdos/ "$SNAP/"
   else
     rsync -a --delete \
       --exclude='node_modules/' --exclude='.venv/' --exclude='venv/' \
       --exclude='__pycache__/' --exclude='dist/' --exclude='build*/' \
       --exclude='.pio/' --exclude='managed_components/' --exclude='references/' \
       --exclude='scratch/' --exclude='*.bin' --exclude='*.elf' \
       --exclude='*.map' --exclude='*.zip' \
       /home/kaber420/Documentos/proyectos/cbdos/ "$SNAP/"
   fi
   ln -sfn "$SNAP" "$DEST/latest"
   ```
2. **Preservación de historia Git:** usar siempre `git mv` en lugar de `mv` o `cp` + `rm`.
3. **Cero estados intermedios rotos:** cada fase es atómica y debe dejar **ESP32-P4** (`esp32_p4_jc4880` / `esp32_p4_v3`) y **ESP32-S3** (`esp32_s3_jc3248`) compilando limpio (cuando el usuario autorice compilar).
4. **Prohibido revertir silenciosamente:** ante cualquier error en una fase, se corrige hacia adelante (*fix-forward*).

---

## 5. Mapa de las 5 Fases de Ejecución

| Fase | Documento | Alcance | Riesgo | Estado |
| :--- | :--- | :--- | :---: | :---: |
| **Fase 1** | [plan_reorganizacion_fase1_raiz_bsp_tools_extras.md](./plan_reorganizacion_fase1_raiz_bsp_tools_extras.md) | Limpieza de builds huérfanos en raíz, `bsp/boards`, `bsp/panels`, unificación en `tools/`, creación de `extras/` y `apps/external/` | Bajo | Completada |
| **Fase 2** | [plan_reorganizacion_fase2_core_lib_services_ui.md](./plan_reorganizacion_fase2_core_lib_services_ui.md) | Extracción de librerías C a `core/lib/`, ordenamiento de `core/src/services/` y `core/src/ui/desktop/` | Medio | Completada |
| **Fase 3** | [plan_reorganizacion_fase3_infraestructura_apps_y_settings.md](./plan_reorganizacion_fase3_infraestructura_apps_y_settings.md) | `AppRegistry::open()`, componente `apps/` dual-target y migración de `settings/`, `system/`, `debug/` | Medio-Alto | Completada |
| **Fase 4** | [plan_reorganizacion_fase4_apps_principales.md](./plan_reorganizacion_fase4_apps_principales.md) | Migración de las 22 apps principales a `apps/main/` (dividida en **4A** y **4B**) | Medio-Alto | Completada |
| **Fase 5** | [plan_reorganizacion_fase5_i18n_iconos_autoregistro.md](./plan_reorganizacion_fase5_i18n_iconos_autoregistro.md) | `lang.hpp` autónomos + tombstones TLV, iconos junto a cada app y auto-registro `tools/gen_apps.py` | Medio | Completada |

---

## 6. Documentos Relacionados

- [plan_modularizacion_apps_e_i18n_desacoplada.md](./plan_modularizacion_apps_e_i18n_desacoplada.md) (precedente directo de `music/`, `files/`, `editor/` y tombstones TLV)
- [especificacion_app_registry_e_iconografia_dinamica.md](./especificacion_app_registry_e_iconografia_dinamica.md)
- [CDT_CANONICAL.md](./CDT_CANONICAL.md) (compilación de `boards/*.json` con `tools/cdtc.py`)
