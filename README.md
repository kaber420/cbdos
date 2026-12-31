# CyBerDeck OS (CBDos)

**CyBerDeck OS (CBDos)** es un sistema operativo embebido modular en C++20 y **LVGL v9.5**, diseñado con una arquitectura desacoplada entre lógica de sistema (`core/`), aplicaciones (`apps/`), interfaces de abstracción de hardware (`HAL`) y paquetes de soporte por placa (`bsp/`).

Soporta múltiples placas y targets desde un único código fuente, con aplicaciones nativas compiladas, micro-aplicaciones dinámicas en **Lua++ (`.luapp`)** y perfiles de compilación adaptables por producto.

---

## Arquitectura

```
+-----------------------------------------------------------------------------+
|  APLICACIONES (apps/)                                                       |
|  apps/main/      Apps nativas auto-registradas (gen_apps, i18n e iconos)    |
|  apps/settings/  Configuración del sistema                                  |
|  apps/system/    Cartuchos, Lua Runner                                      |
|  apps/external/  Micro-aplicaciones .luapp (VM Lua aislada)                 |
+-----------------------------------------------------------------------------+
|  SERVICIOS DEL SISTEMA & UI (core/)                                         |
|  UIManager · AppRegistry · ThemeEngine · SystemModalCoordinator             |
|  NotificationCenter · PermissionManager · LockService · CameraBroker        |
|  PowerManager · ConfigManager · TimeManager · Audio/Radio · Mesh/Network    |
|  HidManager · DuckyInterpreter · USB Host/Device · Kerberos (FIDO2/U2F)     |
+-----------------------------------------------------------------------------+
|  HAL INTERFACES (core/include/cbdos/)                                       |
|  Audio · Camera · Display · Flasher · GPIO · HID · HTTP · Input · Memory    |
|  Network · Persistence · Radio · Serial · Socket · SSH · Storage · UART     |
+-------------------------------------+---------------------------------------+
|  BSPs / TARGETS (bsp/)              |  PERFILES DE PLACA (bsp/boards/)      |
|  esp32_p4_v3 · esp32_p4_jc4880      |  jc4880p443 · jc1060p470 · jc3248w535 |
|  esp32_s3_jc3248 · esp32_c6_slave   |                                       |
+-------------------------------------+---------------------------------------+
```

---

## Capacidades Principales

- **Interfaz y Shell LVGL v9.5:** `UIManager`, `ShellLayoutManager`, `HeaderBar` adaptativa, `QuickSettingsPanel` (Control Panel + centro de notificaciones y toasts globales), `SystemModalCoordinator` y temas dinámicos.
- **Seguridad y Privacidad:** `PermissionManager` (modelo Zero-Trust por capacidad con corte de emergencia en 1 toque), `LockService` (PIN y políticas de bloqueo), y módulo Kerberos (FIDO2/U2F).
- **Aplicaciones Modulares (`apps/main/`):** Cámara (con JPEG por hardware), Galería, Música, Radio, Grabadora, Gestor de Archivos, Editor, Terminal, Flasheador de campo, Navegador, Utilidades, Suites RF/Red (`wifi_shield`, `wifi_strike`, `ble_shield`, `ble_strike`, `lan_recon`, `meshcore`, `omniwisp`, `sdr`, `rest_prober`), HID y TableHub.
- **Extensibilidad Lua++ (`.luapp`):** Runtime Lua aislado con bindings nativos a UI, sistema, audio, HID y red.
- **USB Compuesto:** Modos HID (teclado/ratón + DuckyScript), FIDO2, CDC y USB Host para periféricos y programación de campo.

---

## Perfiles de Compilación (`core/include/cbdos_build_profile.h`)

CBDos permite compilar variantes de producto desde el mismo repositorio mediante flags de perfil:

| Perfil | Propósito |
| :--- | :--- |
| **Cyberdeck Full** *(default)* | Suite completa: utilidades, multimedia, cámara, terminales, red, RF y Lua++. |
| **Cyberdeck RED** | Perfil táctico compacto: elimina multimedia pesada y prioriza herramientas RF/Red. |
| **TableHub Tabletop / KDS** | Variantes dedicadas para kiosco de mesa y pantalla de cocina (KDS) con bloqueo de ajustes. |
| **Cartridges** | Entornos dedicados para emulación y ejecución de cartuchos. |

---

## Compilar y Flashear

### ESP32-P4 (ESP-IDF 5.5)

```bash
. /home/kaber420/esp/esp-idf/export.sh

# BSP P4 v3 (multi-placa)
idf.py -C bsp/esp32_p4_v3 build
idf.py -C bsp/esp32_p4_v3 -p /dev/ttyACM0 flash monitor

# BSP P4 JC4880
idf.py -C bsp/esp32_p4_jc4880 build
idf.py -C bsp/esp32_p4_jc4880 -p /dev/ttyACM0 flash monitor
```

### ESP32-S3 (PlatformIO)

```bash
# Compilar perfil por defecto
pio run -d bsp/esp32_s3_jc3248

# Flashear
pio run -d bsp/esp32_s3_jc3248 -t upload

# Compilar un entorno específico (ej. esp32s3_red, esp32s3_tabletop, esp32s3_kds)
pio run -d bsp/esp32_s3_jc3248 -e esp32s3_red -t upload
```

### Coprocesador ESP32-C6 (SDIO)

```bash
. /home/kaber420/esp/esp-idf/export.sh
idf.py -C bsp/esp32_c6_slave build
```

---

## Documentación Técnica

La documentación de ingeniería, APIs y hardware vive en [`specs/`](specs/README.md):

- **Contrato de Servicios del Sistema:** [`specs/api/system_services_contract.md`](specs/api/system_services_contract.md)
- **Referencia de APIs del Core (SDK):** [`specs/api/core_apis_reference.md`](specs/api/core_apis_reference.md)
- **Crear una App Nativa (`apps/main/`):** [`specs/api/how_to_create_an_app.md`](specs/api/how_to_create_an_app.md)
- **Especificación Lua++ (`.luapp`):** [`specs/api/luapp_specification.md`](specs/api/luapp_specification.md)
- **Arquitectura HAL y Core:** [`specs/architecture/hal_and_core_architecture.md`](specs/architecture/hal_and_core_architecture.md)
- **Hardware, Pinouts y Flasheo:** [`specs/hardware/`](specs/hardware/)

> Portal web de usuario: [kaber420.github.io/cbdos](https://kaber420.github.io/cbdos/) (alojado en [`docs/`](docs/)).

---

## Licencia

Distribuido bajo licencia **GNU General Public License v3.0 (GPLv3)**. Consulta [`LICENSE`](LICENSE) para más detalles.
