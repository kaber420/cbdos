<div align="center">

# CyBerDeck OS (CBDos)

**Sistema operativo embebido con interfaz táctil para convertir placas ESP32 en un cyberdeck portátil para campo, red, USB, RF, seguridad y multimedia.**

![Licencia GPLv3](https://img.shields.io/badge/licencia-GPLv3-blue.svg)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg)
![LVGL 9.5](https://img.shields.io/badge/UI-LVGL%209.5-1F6FEB.svg)
![ESP32](https://img.shields.io/badge/ESP32-P4%20%7C%20S3-E7352C.svg)
![Lua++](https://img.shields.io/badge/apps-.luapp%20(Lua%2B%2B)-2C2D72.svg)

[Qué incluye](#qué-incluye) · [Perfiles](#perfiles-de-compilación) · [Compilar](#compilar-y-flashear) · [Documentación](#documentación) · [Arquitectura](#arquitectura-interna)

</div>

---

## Qué incluye

| Área | Herramientas y capacidades |
| :--- | :--- |
| **Red y Administración en Campo** | Cliente **SSH**, **OmniWisp** (gestión de redes WISP/ISP), escáner de red local (`lan_recon`), pruebas de APIs (`rest_prober`) y app *companion* para controlar dispositivos **MeshCore** conectados por USB/serial. |
| **USB, UART y Flasheo** | **Terminal Serial / UART** para leer y depurar equipos en campo, **Flasheador** autónomo para grabar firmware en otros microcontroladores desde el propio dispositivo, emulación **USB HID / BadUSB** (DuckyScript) y **Deck / Macro Pad USB**. |
| **Análisis RF** | Suites dedicadas para **Wi-Fi**, **BLE** y **SDR**. |
| **Seguridad y Privacidad** | Bloqueo por PIN, control de permisos por aplicación (cámara, micrófono, HID, red y pines de expansión) con corte rápido de privacidad, y token **FIDO2/U2F** (Kerberos). |
| **Multimedia y Utilidades** | Cámara con captura JPEG, galería, reproductor de música, radio por internet, grabadora de audio, gestor de archivos, editor de texto, navegador y utilidades. |
| **Extensibilidad Lua++ (`.luapp`)** | Ejecución de micro-aplicaciones dinámicas desde tarjeta microSD sin necesidad de recompilar el firmware. |

---

## Perfiles de Compilación

CBDos genera distintas variantes de producto desde el mismo código fuente (`core/include/cbdos_build_profile.h`):

| Perfil | Propósito |
| :--- | :--- |
| **Cyberdeck Full** *(default)* | Suite completa: red/RF, USB, cámara, multimedia, utilidades y Lua++. |
| **Cyberdeck RED** | Perfil táctico compacto: elimina multimedia pesada y prioriza herramientas RF/Red. |
| **TableHub Tabletop / KDS** | Variantes dedicadas para kiosco de mesa y pantalla de cocina (KDS) con bloqueo de ajustes. |
| **Cartridges** | Entornos dedicados para emulación y ejecución de cartuchos. |

---

## Compilar y Flashear

### ESP32-P4 (ESP-IDF 5.5)

```bash
. $IDF_PATH/export.sh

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

# Compilar y flashear un perfil específico (ej. esp32s3_red, esp32s3_tabletop, esp32s3_kds)
pio run -d bsp/esp32_s3_jc3248 -e esp32s3_red -t upload
```

### Coprocesador ESP32-C6 (SDIO)

```bash
. $IDF_PATH/export.sh
idf.py -C bsp/esp32_c6_slave build
```

---

## Documentación

Toda la documentación técnica de ingeniería, APIs y hardware se encuentra en [`specs/`](specs/README.md):

- **Contrato de Servicios del Sistema:** [`specs/api/system_services_contract.md`](specs/api/system_services_contract.md)
- **Referencia de APIs del Core (SDK):** [`specs/api/core_apis_reference.md`](specs/api/core_apis_reference.md)
- **Crear una App Nativa:** [`specs/api/how_to_create_an_app.md`](specs/api/how_to_create_an_app.md)
- **Especificación Lua++ (`.luapp`):** [`specs/api/luapp_specification.md`](specs/api/luapp_specification.md)
- **Arquitectura HAL y Core:** [`specs/architecture/hal_and_core_architecture.md`](specs/architecture/hal_and_core_architecture.md)
- **Hardware, Pinouts y Flasheo:** [`specs/hardware/`](specs/hardware/)

> Portal web de usuario: [kaber420.github.io/cbdos](https://kaber420.github.io/cbdos/) (alojado en [`docs/`](docs/)).

---

## Arquitectura Interna

<details>
<summary>Ver resumen de capas para desarrolladores</summary>

El código separa aplicaciones (`apps/`), núcleo en C++20 / LVGL v9.5 (`core/`), interfaces HAL y paquetes por placa (`bsp/`):

```text
apps/ (main · settings · system · external .luapp)
  └── core/ (servicios del sistema · UI LVGL 9.5 · HAL interfaces)
        └── bsp/ (esp32_p4_v3 · esp32_p4_jc4880 · esp32_s3_jc3248 · esp32_c6_slave)
              └── bsp/boards/ (jc4880p443 · jc1060p470 · jc3248w535)
```

</details>

---

## Licencia

Distribuido bajo licencia **GNU General Public License v3.0 (GPLv3)**. Consulta [`LICENSE`](LICENSE) para más detalles.
