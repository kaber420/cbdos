# Plan de Reorganización — Fase 1: Raíz, `bsp/`, `tools/` y `extras/`

**Parte de:** [plan_maestro_reorganizacion_os_cbdos.md](./plan_maestro_reorganizacion_os_cbdos.md)  
**Fecha:** 2026-12-29  
**Riesgo:** Bajo (no se modifica lógica C++)  
**Estado:** Completada (pendiente de verificación de build por el usuario)

---

## 1. Objetivo de la Fase 1

Limpiar la raíz del repositorio para pasar de ~19 carpetas dispersas a una estructura clara donde todo recurso ajeno al firmware esté en `extras/`, las definiciones de hardware vivan dentro de `bsp/` y las utilidades de PC se unifiquen en `tools/`.

---

## 2. Paso 1.0 — Respaldo Incremental Obligatorio

Antes de mover o borrar nada, ejecutar el snapshot `rsync` documentado en la Sección 4 del [Plan Maestro](./plan_maestro_reorganizacion_os_cbdos.md) hacia `~/Documentos/proyectos/respaldos/cbdos/`.

---

## 3. Paso 1.1 — Limpieza de Builds Huérfanos en la Raíz

Directorios de compilación local no rastreados por Git ubicados indebidamente en la raíz:
- `build_jc1060p470/` → eliminar (los builds de P4 v3 deben generarse dentro de `bsp/esp32_p4_v3/build*`).
- `build_red/` → eliminar (los builds de perfil RED deben generarse dentro de `bsp/<target>/build_red`).

> **Verificación previa:** confirmar con `git status -s` y `git ls-files build_jc1060p470 build_red` que no contienen archivos rastreados antes de eliminarlos.

---

## 4. Paso 1.2 — Mover Definiciones de Hardware dentro de `bsp/`

| Origen | Destino | Contenido |
| :--- | :--- | :--- |
| `boards/` | `bsp/boards/` | `jc1060p470.json`, `jc3248w535.json`, `jc4880p443.json` |
| `panels/` | `bsp/panels/` | `jd9165_jc1060_v2.h`, `st7701s_jc4880.h` |

Comandos:
```bash
git mv boards bsp/boards
git mv panels bsp/panels
```

### Actualización Exacta de Rutas (3 archivos)

1. **`bsp/esp32_p4_jc4880/main/CMakeLists.txt`** (líneas ~86–87):
   - Cambiar `../../../boards/jc4880p443.json` → `../../boards/jc4880p443.json`.
   - Comprobar en `bsp/esp32_p4_jc4880/hal/` si algún `#include` referencia `panels/st7701s_jc4880.h` y ajustar la ruta si existe.

2. **`bsp/esp32_p4_v3/main/CMakeLists.txt`** (líneas ~9 y ~64):
   - Cambiar `_dt_json` de:
     ```cmake
     set(_dt_json "${CMAKE_CURRENT_LIST_DIR}/../../../boards/${CBDOS_BOARD}.json")
     ```
     a:
     ```cmake
     set(_dt_json "${CMAKE_CURRENT_LIST_DIR}/../../boards/${CBDOS_BOARD}.json")
     ```
   - **Pitfall crítico:** cambiar en `INCLUDE_DIRS`:
     ```cmake
     "${CMAKE_CURRENT_LIST_DIR}/../../.."
     ```
     por:
     ```cmake
     "${CMAKE_CURRENT_LIST_DIR}/../.."
     ```
     De este modo, la clave `"panel_header": "panels/jd9165_jc1060_v2.h"` de `bsp/boards/jc1060p470.json` sigue resolviendo directamente a `bsp/panels/jd9165_jc1060_v2.h` sin tener que editar los JSON.

3. **`bsp/esp32_s3_jc3248/scripts/gen_device_tree.py`** (línea ~10):
   - Cambiar:
     ```python
     input_json = os.path.join(workspace_root, "boards", "jc3248w535.json")
     ```
     por:
     ```python
     input_json = os.path.join(workspace_root, "bsp", "boards", "jc3248w535.json")
     ```

---

## 5. Paso 1.3 — Unificación de Herramientas de Sistema en `tools/`

Mover los scripts de PC desde `scripts/` hacia `tools/`:

| Origen | Destino |
| :--- | :--- |
| `scripts/backup_flash.py` | `tools/firmware/backup_flash.py` |
| `scripts/restore_backup.sh` | `tools/firmware/restore_backup.sh` |
| `scripts/release_firmware.sh` | `tools/firmware/release_firmware.sh` |
| `scripts/make_release_ini.py` | `tools/firmware/make_release_ini.py` |
| `scripts/convert_wallpapers.py` | `tools/wallpapers/convert_wallpapers.py` |
| `scripts/set_default_wallpaper.py` | `tools/wallpapers/set_default_wallpaper.py` |

> **Pitfall crítico:** en `tools/firmware/release_firmware.sh` (línea 21), actualizar:
> ```bash
> ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
> ```
> por:
> ```bash
> ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
> ```
> para que `$ROOT` siga apuntando a la raíz de `cbdos/`. Revisar si `restore_backup.sh` o `backup_flash.py` calculan la raíz del repo de forma relativa y ajustar igual.

---

## 6. Paso 1.4 — Recursos Externos en `extras/` y Apps `.luapp` en `apps/external/`

| Origen | Destino | Motivo |
| :--- | :--- | :--- |
| `apps/ubiquiti.luapp` | `apps/external/ubiquiti.luapp` | App dinámica Lua para MicroSD |
| `resources/apps/roku_remote.luapp` | `apps/external/roku_remote.luapp` | App dinámica Lua para MicroSD |
| `assets/lottie/` | `extras/sdcard/lottie/` | Animaciones JSON para MicroSD |
| `resources/tts/` | `extras/sdcard/tts/` | Modelos de voz PicoTTS para MicroSD |
| `scripts/demo_badusb.dd` | `extras/sdcard/payloads/demo_badusb.dd` | Payload demo BadUSB |
| `scripts/lua/` | `extras/sdcard/lua/` | Demos Lua para MicroSD |
| `scripts/games/` | `extras/sdcard/games/` | Juegos demo `.p8` para MicroSD |
| `site/` | `extras/web/site/` | Web Svelte de documentación/releases |
| `manual/` | `extras/web/manual/` | Manual de usuario en Markdown |

### Pitfalls Críticos a Actualizar en el Mismo Turno

1. **`extras/web/site/vite.config.ts` (línea 9):**
   - Cambiar `outDir: '../docs'` → `outDir: '../../../docs'` para que `docs/` en la raíz (GitHub Pages) siga recibiendo la compilación web.
2. **`extras/web/site/src/lib/ManualsSection.svelte`:**
   - Actualizar las rutas visibles `manual/...` → `extras/web/manual/...`.
3. **`.gitignore`:**
   - Actualizar `site/node_modules/` → `extras/web/site/node_modules/`.
   - Actualizar `site/dist/` → `extras/web/site/dist/`.
4. **Limpieza:** eliminar directorios vacíos `assets/`, `resources/` y `scripts/`.

> **Se conserva `docs/` en la raíz** para no alterar la configuración de GitHub Pages del repositorio.

---

## 7. Criterios de Verificación de la Fase 1

1. La raíz de `cbdos/` contiene únicamente las carpetas previstas (`core/`, `apps/`, `bsp/`, `tools/`, `specs/`, `extras/`, `docs/`, más los ignorados por Git `references/`, `scratch/` si existen).
2. `grep -rnE "(\.\./boards|boards/jc)" bsp/` no devuelve rutas obsoletas.
3. Con autorización explícita del usuario para compilar:
   - `python3 tools/cdtc.py bsp/boards/jc1060p470.json /tmp/test_dt.h` termina con código 0.
   - Compilación limpia de **ESP32-P4** (`esp32_p4_jc4880` / `esp32_p4_v3`) y **ESP32-S3** (`esp32_s3_jc3248`).
4. `git status -s` refleja únicamente renombres (`R`), ediciones en los archivos de ruta indicados y cero archivos huérfanos no previstos.
