# Plan de Reorganización — Fase 5: Autocontención Total (i18n, Iconos y Auto-registro)

**Parte de:** [plan_maestro_reorganizacion_os_cbdos.md](./plan_maestro_reorganizacion_os_cbdos.md)  
**Fecha:** 2026-12-29  
**Riesgo:** Medio (requiere respetar la invariante de índices TLV en `language.hpp`)  
**Estado:** Completada (pendiente de verificación de compilación dual-target cuando el usuario lo indique)

---

## 1. Objetivo de la Fase 5

Lograr que **cada aplicación en `apps/` sea 100% autocontenida**: idioma propio, icono propio y registro automático mediante un script pre-build, de modo que **agregar una nueva app en el futuro consista únicamente en crear su carpeta dentro de `apps/main/`** sin editar `core/` ni listas manuales.

---

## 2. Paso 5.0 — Respaldo Incremental Obligatorio

Ejecutar snapshot `rsync` en `~/Documentos/proyectos/respaldos/cbdos/`.

---

## 3. Paso 5.1 — Diccionarios Locales `lang.hpp` + Tombstones TLV en Core

Siguiendo el patrón ya probado en [plan_modularizacion_apps_e_i18n_desacoplada.md](./plan_modularizacion_apps_e_i18n_desacoplada.md):

1. **Renombrar/unificar** los diccionarios ya existentes al nombre estándar `lang.hpp` dentro de cada app (`MusicPlayerLanguage.hpp`, `FileManagerLanguage.hpp`, `TextEditorLanguage.hpp`, `TableHubLanguage.hpp`).
2. **Crear `lang.hpp`** propio bajo `namespace cbdos::apps::<app>::lang` (consultando `cbdos::lang::getLanguage()`) para las apps que aún dependen de `core/include/cbdos/language.hpp` o tienen textos fijos:
   - `settings/` (incluyendo textos de `pages/`)
   - `system/lua_runner/`, `system/cartridge/`
   - `main/terminal/`, `main/utilities/`, `main/flasher/`, `main/hid/`, `main/deck/`
   - `main/radio/`, `main/gallery/`, `main/recorder/`
   - `main/kerberos/`, `main/meshcore/`, `main/omniwisp/`, `main/restprober/`, `main/lan_recon/`, `main/tlv_browser/`
   - `main/wifi_shield/`, `main/ble_shield/`, `main/wifi_strike/`, `main/ble_strike/`, `main/sdr/`
3. **Invariante TLV obligatoria en `core/`:**
   - En `core/include/cbdos/language.hpp`: **NUNCA renumerar `StrId`**. Marcar las claves migradas como:
     ```cpp
     STR_TERM_TITLE = 0x00AD, // DEPRECATED: migrado a apps/main/terminal/lang.hpp - Reservado TLV
     ```
   - En `core/src/system/language.cpp`: reemplazar las entradas correspondientes en `lang_es[]` y `lang_en[]` por `""` (tombstone), conservando intacto el `static_assert` y el mapeo futuro de paquetes TLV `0xE0`.
   - Dejar en `core/include/cbdos/language.hpp` **únicamente** textos propios del SO: escritorio, modales globales (PIN, USB, selector de idioma, About, Diagnóstico), estados de barra superior y nombres genéricos de error.

---

## 4. Paso 5.2 — Iconos Propios Junto a Cada App

Mover los iconos específicos de aplicaciones fuera de `core/assets/icons/` (o `core/src/ui/assets/`) hacia su app dueña como `icon.hpp` / recurso local:

- `app_browser` → `apps/main/tlv_browser/`
- `app_cartridge` → `apps/system/cartridge/`
- `app_config` → `apps/settings/`
- `app_editor` → `apps/main/editor/`
- `app_files` → `apps/main/files/`
- `app_flasher` → `apps/main/flasher/`
- `app_gallery` → `apps/main/gallery/`
- `app_lua` → `apps/system/lua_runner/`
- `app_music` → `apps/main/music/`
- `app_radio` → `apps/main/radio/`
- `app_recorder` → `apps/main/recorder/`
- `app_terminal` → `apps/main/terminal/`
- `app_utilities` → `apps/main/utilities/`

Dejar en `core/src/ui/icons/` únicamente iconos del sistema operativo (batería, Wi-Fi, BLE, USB, barra superior, botones globales).

---

## 5. Paso 5.3 — Auto-registro Declarativo Pre-Build (`tools/gen_apps.py`)

Siguiendo exactamente el patrón probado de `tools/cdtc.py` + `bsp/esp32_s3_jc3248/scripts/gen_device_tree.py`:

### Diseño de `tools/gen_apps.py`
1. Escanea `apps/{main,settings,system,debug}/*/app.hpp` (o `app.json` mínimo con `id`, `feature_guard`, `namespace`).
2. Genera en el directorio de build (`generated/apps_registry_gen.cpp`, **no ensuciando el árbol fuente**) una única función:
   ```cpp
   void cbdos_register_builtin_apps(cbdos::ui::AppRegistry& registry) {
   #if CBDOS_FEATURE_MULTIMEDIA
       cbdos::apps::music::registerApp(registry);
       cbdos::apps::radio::registerApp(registry);
   #endif
       // ...
   }
   ```
3. **Por qué este método y no constructores estáticos:** en ESP-IDF y PlatformIO, el linker descarta `.o` no referenciados de archivos estáticos (`.a`), provocando que los auto-registros con `static AutoReg` fallen en silencio. La función generada por `tools/gen_apps.py` es **100% explícita, determinista y segura**.
4. Integración:
   - **ESP-IDF (P4):** `add_custom_command` en `apps/CMakeLists.txt` (igual que `generate_board_config`).
   - **PlatformIO (S3):** hook `pre:../../tools/gen_apps.py` (o wrapper en `bsp/esp32_s3_jc3248/scripts/`).

---

## 6. Criterios de Verificación de la Fase 5

1. Ninguna app en `apps/` depende de cadenas `STR_APP_*` o `STR_*` de otras apps en `core/include/cbdos/language.hpp`.
2. `static_assert` de `lang_es[]` / `lang_en[]` en `core/src/system/language.cpp` pasa sin renumerar ningún `StrId`.
3. `python3 tools/gen_apps.py` genera `apps_registry_gen.cpp` limpio y determinista.
4. `AppRegistry.cpp` se reduce a la lógica de catálogo/búsqueda/despacho + la llamada a `cbdos_register_builtin_apps(*this)`.
5. Con autorización explícita del usuario para compilar: compilación limpia dual-target (**ESP32-P4** y **ESP32-S3**), y prueba de creación/ocultación de una app en un perfil (`LITE` / `RED`).
