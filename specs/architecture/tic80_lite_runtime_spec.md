# Especificación de Arquitectura: TIC-80 Lite Runtime (Solo Lua, Sandboxed, Perezoso)

**Estado:** Fase 1 (MVP) Implementada y Verificada en Hardware (JC1060P470, ESP32-P4 v3.2 — probado con `neomimi_clock.tic`)  
**Licencia del núcleo:** MIT (`core/lib/tic80/LICENSE`) — compatible con GPLv3 de CBDos  
**Plataformas:** ESP32-P4 (JC1060P470 landscape 1024×600 y JC4880 portrait 480×800, escala 2× exacta `480×272`) y ESP32-S3 (escala 1× `240×136`)

---

## 1. Principios de Diseño

1. **Un solo intérprete Lua:** Se reutiliza `core/lib/liblua` (Lua 5.4.7 con `-DLUA_32BITS`). No se duplica ninguna VM ni se añaden otros lenguajes (sin JS, Wren, Ruby, Python, WASM, Fennel, etc.).
2. **Carga 100% perezosa (no demonio):**
   - Al arrancar CBDos: **26 bytes** en SRAM interna (`draw.c.obj`), **0 bytes** de PSRAM y **0% CPU** consumidos.
   - Al abrir un cartucho `.tic`: `Tic80Runtime` lee el archivo con `fopen`/`fread` directo a PSRAM, instancia `tic80core` y el `lua_State` en **PSRAM**.
   - Al salir (`Stop` o `onDestroy`): se ejecuta `tic80_delete()` (incluyendo `tic80_draw_cleanup()` para liberar `ZBuffer`), devolviendo el 100% de la memoria.
3. **Gestión estricta de SRAM interna (`core/lib/tic80/src/core/draw.c`):**
   - `ZBuffer` (**255 KB** para `ttri()` con depth) se reserva de forma perezosa en PSRAM únicamente si un cartucho lo solicita.
   - `fillQueue` (6.3 KB), `FillVisited` (4.0 KB) y `SidesBuffer` (0.5 KB) viven en `.ext_ram.bss` (`EXT_RAM_BSS_ATTR`).
   - Esto preserva la SRAM interna DMA (~346 KB libres en arranque en JC1060P470) para MicroSD (`sdmmc`), Wi-Fi (`eh_sdio`) y USB.
4. **Sandbox estricto (Zero-Trust):**
   - **Librerías permitidas:** `_G` (base filtrada), `coroutine`, `table`, `string`, `math`, `utf8` + API virtual TIC-80 (`peek`/`poke` acotados a RAM virtual).
   - **Bloqueados:** `io`, `os`, `package`, `debug`, `dofile`, `loadfile` y **ningún** binding `cbdos.*` (sin acceso a Vault, Kerberos, HID, red ni FS).
   - **Manejo de errores sin `debug`:** `msghandler()` en `core/lib/tic80/src/api/luaapi.c` usa `luaL_traceback()` nativo en C en lugar de `debug.traceback`, evitando exponer `debug` (que permitiría `debug.sethook(nil)`) y previniendo recursión infinita de stack.
   - **Límite de memoria Lua:** asignador PSRAM personalizado con tope duro de **12 MB** (`TIC80_LUA_MAX_MEM_BYTES`).
   - **Límite de instrucciones por frame:** `lua_sethook` con `LUA_MASKCOUNT` (**2,000,000** instrucciones/frame, `TIC80_LUA_MAX_INSTR_PER_FRAME`) reiniciado antes de cada tick para evitar cuelgues o disparos de watchdog.
   - **Validación de entrada:** tamaño de archivo `.tic` `1..512 KB` y rechazo explícito de cartuchos no-Lua (comentarios `//` o metatag `script:` distinto de `lua`).
5. **Superficie mínima:** Se excluyen el editor/studio de TIC-80, exportadores PNG/GIF/WAV, FFT/VQT (`TIC80_FFT_UNSUPPORTED`, 12 stubs que retornan `0.0`), ROMs de demo embebidas y soporte de red.

---

## 2. Pipeline Gráfico y Entradas

### Video (RGB565 sin tinte azul)
- `tic80_create()` se inicializa con **`TIC80_PIXEL_COLOR_BGRA8888`**.
- En memoria escribe bytes `[B, G, R, 0xFF]`, que en RISC-V little-endian equivalen a `0xFFRRGGBB`, permitiendo conversión directa y exacta a RGB565 (`((p >> 8) & 0xF800) | ((p >> 5) & 0x07E0) | ((p >> 3) & 0x001F)`).
- Escala entera exacta: **2× (`480×272`)** si `dispW >= 480`, **1× (`240×136`)** en caso contrario.

### Entradas unificadas (`Tic80Input`)
| Fuente | API TIC-80 | Implementación en `Tic80View` |
| :--- | :--- | :--- |
| Gamepad táctil | `btn()` / `btnp()` | D-Pad + A/B/X/Y reactivos (`PRESSED`/`RELEASED`/`PRESS_LOST`) sobre bitmask `uint8_t`. |
| Toque en pantalla | `mouse()` | `m_canvas` clickable mapeado a `0..239 × 0..135` + offset `TIC80_MARGIN_LEFT`/`TIC80_MARGIN_TOP`. |
| Teclado virtual `KB` | `key()` / `keyp()` | `lv_keyboard` flotante desplegable; mapeo a `tic_key_*` con retención de **2 frames**. |

---

## 3. Componentes

| Ruta | Responsabilidad |
| :--- | :--- |
| `core/lib/tic80/` | Subconjunto mínimo MIT de `tic80core` (solo Lua), stub `blip_buf.h` en Fase 1, `msghandler` con `luaL_traceback`, `draw.c` en PSRAM y hooks débiles `tic80_cbdos_alloc/realloc/free`. |
| `core/src/services/tic80/Tic80Runtime.{hpp,cpp}` | Servicio perezoso: overrides PSRAM, lectura directa `fopen`/`fread`, validación Lua, reset del hook por frame, `Tic80Input` y conversión BGRA8888 → RGB565 (1× o 2×). |
| `apps/system/tic80/Tic80View.{hpp,cpp}` | Vista LVGL v9.5 (`BaseView`): layout adaptable (landscape/portrait), canvas RGB565 táctil en PSRAM, botón `KB`, controles `Cargar .tic`/`Reset`/`Stop` y buscador libre de directorios en cuadrícula multi-columna con scroll y carpeta fijable (`Fijar`). |
| `apps/system/tic80/app.hpp` | Registro en `AppRegistry` (`id = "tic80"`, `handledExtensions = { ".tic" }`). |
| `apps/main/files/FileManagerView.cpp` | Integración para abrir archivos `.tic` directamente desde cualquier directorio (icono verde). |

---

## 4. Fases Posteriores

- **Fase 2 — Audio y Multi-Target:** Reemplazar `core/lib/tic80/src/blip_buf.h` por `blip_buf.c` real y conectar `tic80_sound()` al `AudioHAL` I2S. Validar compilación y consumo Flash en ESP32-S3.
- **Fase 3 — Permisos Opcionales:** Exponer únicamente llamadas explícitas y acotadas (ej. HTTP solo lectura) mediadas por `PermissionManager::requestAccess()` con `CallerOrigin::External` y corte de emergencia `beginActiveUsage()` / `revokeActive()`.
- **Notas de relojes `.tic`:** Ver `plans/notes/tic80_relojes_y_mejoras_pendientes.md`.
