# Especificación Técnica: ABI Nativa de CBDos (C Versionada + Shim C++) y Cargador en PSRAM

**Estado:** Borrador Arquitectónico  
**Plataforma Principal:** ESP32-P4 (`bsp/esp32_p4_jc4880`) — Arquitectura RISC-V con ejecución desde PSRAM  
**Referencia de Inspiración:** Modelo de contenedor relocalizable e interfaces versionadas de `references/ESP32_P4_Launcher` (`papp_abi.h` / `lx_loader`), adaptado 100% a la arquitectura y subsistemas propios de CBDos.

---

## 1. Objetivo y Principios de Diseño

Permitir que aplicaciones y herramientas de CBDos se compilen de forma independiente al firmware principal y se ejecuten directamente desde **PSRAM** cargándolas desde **MicroSD**, **USB** o **PC (Serial / Wi-Fi DevLink)** sin reflashear la memoria flash ni reiniciar el dispositivo.

### Reglas inviolables
1. **Frontera C pura en el binario (`cbdos_abi.h`):** Ningún `std::string`, `std::vector`, excepción C++, RTTI o `vtable` C++ cruza la frontera entre el firmware host (Flash) y la aplicación cargada (PSRAM).
2. **Transparencia total en el código de la app (`cbdos_sdk_bridge.cpp`):** Las aplicaciones externas siguen incluyendo los headers públicos de `core/include/cbdos/*.hpp` y llamando a `cbdos::display::*`, `cbdos::storage::*`, `cbdos::network::*`, etc. El SDK de la app traduce esas llamadas C++ hacia la ABI en C de forma transparente.
3. **Versionado hacia adelante:** Cada interfaz inicia con una cabecera `{ id, version, size }`. Las nuevas funciones solo se añaden al final de la estructura incrementando `version`, garantizando compatibilidad binaria con apps compiladas contra versiones anteriores del SO.
4. **Cero dependencias de ESP-IDF en las apps:** Las apps se compilan únicamente contra `cbdos_abi.h`, el SDK de CBDos (`cbdos_sdk_bridge.cpp`) y el toolchain bare/newlib `riscv32-esp-elf`.
5. **Rastreo y limpieza de recursos:** Todo recurso asignado por la app (PSRAM, SRAM DMA, archivos abiertos, tareas RTOS, mutexes, timers, widgets LVGL) queda registrado bajo el contexto de la app para ser reclamado limpiamente al salir o ante un cierre forzado.

---

## 1.1 Convención de Nombres (Decidida)

* **Símbolos C:** prefijo `cbd_` (tipos/funciones, ej. `cbd_iface_hdr_t`) y `CBD_` (constantes, ej. `CBD_SYS`). Se evita `cb_` porque en el código existente significa *callback* (`cb_arg`, `cb_ctx`).
* **IDs de interfaz (FourCC):** neutros, sin prefijo del proyecto: `'SYS '`, `'MEM '`, `'LOG '`, `'RTOS'`, `'FS  '`, `'DISP'`, `'INPT'`, `'UI  '`, `'LVGL'`, `'AUDI'`, `'NET '`, `'BLE '`, `'RADI'`, `'USB '`. Un rebrand solo cambia los prefijos de símbolos, no el formato binario.
* **Contenedor:** extensión `.cbx`, magic `CBX1`. Header público: `cbdos_abi.h`.
* En las tablas de este documento los IDs se escriben sin espacios de relleno (`SYS`, `FS`).

---

## 2. Arquitectura General en Capas

```
┌────────────────────────────────────────────────────────────────────┐
│  App Externa (.cbx en MicroSD / USB / RAM desde PC)                │
│  Código fuente idéntico a apps/main/* (usa cbdos::* y LVGL 9.5)    │
├────────────────────────────────────────────────────────────────────┤
│  SDK Shim C++ (cbdos_sdk_bridge.cpp — compilado dentro de la app)  │
│  Reconstruye std::string / std::vector en el heap propio de la app │
├─────────────────────────── ABI C (PSRAM) ──────────────────────────┤
│  Tabla de interfaces versionadas (cbdos_abi.h)                     │
│  CBD_SYS · CBD_MEM · CBD_LOG · CBD_RTOS · CBD_FS · CBD_DISP · CBD_INPT    │
│  CBD_UI  · CBD_LVGL· CBD_AUDI· CBD_NET  · CBD_BLE· CBD_RADI · CBD_USB ... │
├─────────────────────────── Host (Flash) ───────────────────────────┤
│  Cargador PSRAM (cbdos_loader) + Resource Tracker                  │
│  Proveedores C -> cbdos::* (core/ + bsp/esp32_p4_jc4880/hal/)      │
└────────────────────────────────────────────────────────────────────┘
```

---

## 3. Contenedor Binario Relocalizable (`.cbx`)

Inspirado en el formato `PAP2` de `papp_abi.h`, el archivo `.cbx` (CBDos Executable) empaqueta un `.elf` compilado con `-q` (preservando relocalizaciones) mediante una herramienta de PC (`cbx_pack.py`):

```
┌────────────────────────────────────────────────────────┐
│ cbx_header_t (64 bytes)                                │  Magic "CBX1", versión, tamaños, CRCs, entry_off
├────────────────────────────────────────────────────────┤
│ Imagen SLOW (código + rodata + data -> PSRAM)          │  Mapeada como ejecutable tras writeback/icache inv
├────────────────────────────────────────────────────────┤
│ Imagen FAST opcional (código/datos críticos -> SRAM)   │  Para ISRs / audio / DSP con sección .cbx_fast
├────────────────────────────────────────────────────────┤
│ Tabla de relocalizaciones compactas RISC-V             │  ABS32, HI20, LO12_I/S, PCREL_HI20/LO12, DIFF32
└────────────────────────────────────────────────────────┘
```

* **Dentro de la imagen SLOW** viven:
  * El **Manifiesto (`cbx_manifest_t`)**: nombre de la app, ID, versión, autor, requisitos de RAM y flags de permisos (ej. red, USB, almacenamiento).
  * La **Tabla de Imports (`cbx_import_t[]`)**: lista de interfaces (`id`, `min_version`, `required/optional`) que el cargador valida y rellena con los punteros reales del firmware host antes de ejecutar `main()`.
* **`.bss`** no se almacena en el archivo; el cargador reserva su tamaño y lo pone a cero.

### Flujo de carga en el ESP32-P4
1. Validar cabecera (`CBX1`), versión de formato y CRC32 de imagen y relocalizaciones.
2. Verificar compatibilidad de imports (`REQUIRED` debe existir con `version >= min_version`).
3. Reservar memoria en PSRAM (vía `cbdos::mem::alloc_psram` alineada a caché) y en SRAM interna si `fast_image_size > 0`.
4. Copiar imágenes desde MicroSD / USB / buffer de red (PC `run-ram`) y limpiar `.bss`.
5. Aplicar relocalizaciones RISC-V (absolutas y cruces `SLOW ↔ FAST`).
6. Escribir los punteros de las interfaces solicitadas en la tabla de imports de la app.
7. Sincronizar caché de datos (`Cache_WriteBack_Addr`), mapear la región PSRAM como ejecutable e invalidar caché de instrucciones.
8. Crear la tarea RTOS de la app bajo el `ResourceTracker`, ejecutar constructores C++ (`.init_array`) y llamar al punto de entrada.
9. Al salir (o al forzar cierre), detener tareas hijas, liberar widgets/timers LVGL asociados y liberar archivos y memoria.

---

## 4. Diseño de la ABI en C (`cbdos_abi.h`)

### 4.1 Cabecera común e Import Table

```c
#define CBD_FOURCC(a, b, c, d) \
    ((uint32_t)(a) | ((uint32_t)(b) << 8) | ((uint32_t)(c) << 16) | ((uint32_t)(d) << 24))

typedef struct {
    uint32_t id;       /* Ej. CBD_FOURCC('F','S',' ',' ') */
    uint16_t version;  /* Versión provista por el firmware host */
    uint16_t size;     /* sizeof(struct) del proveedor para chequeo seguro */
} cbd_iface_hdr_t;

typedef struct {
    uint32_t id;
    uint16_t min_version;
    uint8_t  flags;    /* 0 = REQUIRED, 1 = OPTIONAL */
    uint8_t  reserved;
    const cbd_iface_hdr_t* ptr; /* Rellenado por el loader antes de main() */
} cbd_import_t;
```

### 4.2 Mapa de Interfaces 1-a-1 con `core/include/cbdos/`

| ID ABI | Subsistema CBDos (`core/include/cbdos/`) | Estrategia de Frontera C (1-a-1) |
| :--- | :--- | :--- |
| `SYS` | `system.hpp`, `board_identity.hpp`, `time.hpp` | Versión de CBDos, `board_id`, `time_us`, epoch/NTP, salida controlada (`exit(code)`). |
| `MEM` | `memory.hpp` | `alloc_psram`, `realloc_psram`, `alloc_dma`, `alloc_internal`, `realloc_internal`, `free_mem` (rastreadas por app). |
| `LOG` | `log.hpp` | `write(level, tag, msg)` (formateado en el lado de la app con `vsnprintf` hacia la función C). |
| `RTOS` | `rtos.hpp` | `createTask`, `deleteTask`, `sleepMs`, `createMutex`, `lockMutex`, `unlockMutex`, `deleteMutex` (registradas en el tracker). |
| `FS` | `storage.hpp` | `mountSd`, `unmountSd`, `isSdMounted`, `fileExists`, `deleteFile`, `copyFile`, `makeDir`, `getStats(type, &c_stats)`, `readFile`/`writeFile` con buffers C, `listDir(path, includeDeleted, cb, ctx)` + stream I/O (`open`/`read`/`write`/`seek`/`close` para hooks `stdio`). |
| `DISP` | `display.hpp` | `getCapabilities(&caps)`, `setBrightness`, `getBrightness`, `getFramebuffer`, `flush`, `lock`, `unlock`, `setOrientation`, `getOrientation`, `isLandscape` (1-a-1 directo). |
| `INPT` | `input.hpp` | Eventos táctiles, teclado físico/USB HID y botones del sistema. |
| `UI` | `ui.hpp` + `BaseView` / `HeaderBar` | `showNotification`, `openDashboard`, `toggleQuickSettings`, registro de vista raíz en el contenedor de CBDos y ciclo de vida de la vista. |
| `LVGL` | LVGL 9.5 (`LVGL_Port.cpp`) | Tabla curada/generada de símbolos LVGL 9.5 usados por las apps (`lv_obj_*`, `lv_label_*`, `lv_btn_*`, estilos, timers) para evitar duplicar ~600 KB de LVGL por app. |
| `AUDI` | `audio.hpp` | `IAudioSink` (`init`, `deinit`, `write`, `setVolume`, `getVolume`, `setSampleRate`, `mute`, `playTone`) e `IAudioSource` (`init`, `deinit`, `read`, `setMicGain`, `getPeakLevel`). |
| `NET` | `network.hpp`, `http.hpp`, `socket.hpp` | `connectWifi`, `connectWifiStatic`, `disconnectWifi`, `getStatus`, `isConnected`, `getIpAddress(buf, len)`, `getRssi`, Ethernet stats/config y cliente HTTP/Sockets planos. |
| `BLE` | `ble.hpp` | Escaneo GAP, conexión/GATT y payloads BLE sin estructuras STL. |
| `RADI` | `radio.hpp`, `mesh/*`, `uart.hpp`, `gpio.hpp` | Interfaces opcionales (`OPTIONAL`) para módulos especializados (radio, mesh, UART, GPIO) según permisos del manifiesto. |
| `USB` | `usb_manager.hpp`, `usb_host.hpp`, `hid.hpp` | Consulta de modo USB activo (`UsbManager`) y acceso controlado a HID/Host. |

---

## 5. El Shim C++ Transparente (`cbdos_sdk_bridge.cpp`)

Para que el código de una app (por ejemplo, una vista en `apps/main/`) compile sin modificar sus llamadas a `cbdos::*`, el SDK de apps externas provee la implementación de los namespaces de `core/include/cbdos/`:

### Ejemplo con un subsistema POD (`display.hpp`)
```cpp
// En cbdos_sdk_bridge.cpp (compilado dentro de la app .cbx)
namespace cbdos::display {
    void setBrightness(uint8_t percent) {
        g_abi.disp->set_brightness(percent);
    }
    DisplayCaps getCapabilities() {
        cbd_display_caps_t c{};
        g_abi.disp->get_capabilities(&c);
        return DisplayCaps{c.width, c.height, c.has_hw_2d, c.target_fps, c.is_touch_supported};
    }
}
```

### Ejemplo con tipos STL (`storage.hpp`)
```cpp
// En cbdos_sdk_bridge.cpp (usa el heap propio de la app para std::vector / std::string)
namespace cbdos::storage {
    std::vector<FileEntry> listDir(const char* path, bool includeDeleted) {
        std::vector<FileEntry> result;
        g_abi.fs->list_dir(path, includeDeleted,
            [](const cbd_file_entry_t* e, void* ctx) {
                auto* vec = static_cast<std::vector<FileEntry>*>(ctx);
                FileEntry item;
                item.name = e->name; // std::string asignado en el heap de la app
                item.size = e->size;
                item.isDirectory = e->is_directory;
                item.isDeleted = e->is_deleted;
                item.startCluster = e->start_cluster;
                vec->push_back(std::move(item));
            },
            &result
        );
        return result;
    }
}
```

**Ventaja clave:** El mismo archivo fuente de una app puede compilarse:
* **Estáticamente en Flash** (enlazando contra `core/src/` y `bsp/`).
* **Dinámicamente en PSRAM (`.cbx`)** (enlazando contra `cbdos_sdk_bridge.cpp`).

---

## 6. Canales de Ejecución y Desarrollo Rápido

Una vez implementado el cargador y la ABI, las apps `.cbx` podrán lanzarse desde tres orígenes usando el mismo loader en memoria:
1. **MicroSD (`/sd/cbdos/apps/*.cbx`):** Listadas automáticamente en `AppRegistry` junto a las apps integradas.
2. **USB Drive / MSC:** Ejecución directa de herramientas portables desde una memoria USB conectada al puerto Host del P4.
3. **PC (DevLink Serial / Wi-Fi `run-ram`):** Envío directo del `.cbx` por USB o TCP a un buffer temporal en PSRAM para pruebas instantáneas sin desgastar la flash ni sacar la tarjeta SD.

---

## 7. Plan de Implementación por Fases (Propuesta)

* **Fase 1 — Contenedor y Loader mínimo:** Definir `cbdos_abi.h` base (`SYS`, `MEM`, `LOG`, `RTO`), portar el relocalizador RISC-V para PSRAM en `bsp/esp32_p4_jc4880` y crear `cbx_pack.py`. Meta: ejecutar un "Hello World" desde MicroSD.
* **Fase 2 — Subsistema de Almacenamiento y Pantalla:** Implementar `FS` (`storage.hpp` + hooks `stdio`), `DIS` (`display.hpp`) y `INP` (`input.hpp`).
* **Fase 3 — UI Nativa y LVGL 9.5:** Implementar `UII` + `LVG` (exportando LVGL 9.5 y `BaseView`/`HeaderBar`) y validar compilando una app real de `apps/main/` como `.cbx` externo.
* **Fase 4 — Conectividad y Carga desde PC (`run-ram`):** Exponer `AUD`, `NET`, `BLE` y añadir el endpoint de carga directa por Serial/Wi-Fi desde la PC.

---

## 8. Modelo de Permisos, Proxies de Privacidad y Responsabilidad

Para aplicaciones que solicitan acceso a periféricos sensibles (ej. un agente de IA por voz que requiere micrófono, audio y red), el cargador de CBDos implementa un modelo de permisos basado en capacidades (*capability-based*) sobre la tabla de imports:

### 8.1 Detección y Autorización
* Antes de ejecutar `main()`, el cargador inspecciona las interfaces solicitadas (en `cbx_manifest_t` / `cbd_import_t[]` o en la tabla de imports de adaptadores externos):
  * `AUD` (micrófono / altavoz), `NET` (red / internet), `BLE` (Bluetooth), `FS` (almacenamiento), `USB` (USB Host / HID), `RAD` (radio / GPIO / UART).
* Si la aplicación no cuenta con una decisión persistida en `/sd/cbdos/permissions/<app_id>.json`, CBDos presenta un modal nativo LVGL solicitando autorización explícita:
  * **Permitir siempre** / **Solo esta vez** / **Denegar**.
* Si el usuario deniega una interfaz `OPTIONAL`, el cargador inyecta `NULL`. Si se restringe una interfaz `REQUIRED`, se cancela el arranque o se entrega un proxy que retorna error/silencio de forma controlada.

### 8.2 Proxies de Tiempo de Ejecución e Indicadores de Privacidad
En lugar de entregar punteros crudos al hardware, el cargador envuelve las interfaces sensibles con proxies ligeros:
* **Indicador activo en `HeaderBar`:** Al abrir o leer del micrófono (`IAudioSource`), el proxy notifica al shell para mostrar un indicador visual persistente de micrófono activo, evitando capturas silenciosas.
* **Path-Jailing en `FS`:** Por defecto, el acceso a archivos puede confinarse al directorio privado de la app (`/sd/cbdos/data/<app_id>/`), requiriendo permiso explícito adicional para acceder al resto de la MicroSD.
* **Revocación en caliente:** Si el usuario revoca un permiso (ej. silenciar micrófono o cortar red desde QuickSettings), el proxy detiene el flujo de datos de inmediato sin provocar fallos en la app.
* **Limpieza garantizada:** Al cerrar la app, el `ResourceTracker` libera automáticamente los streams de audio/micrófono, sockets y apaga los indicadores del `HeaderBar`.

---

## 9. Runtimes en PSRAM y Adaptadores de Ecosistemas Externos

Gracias a que el ESP32-P4 permite ejecutar código RISC-V directamente desde PSRAM, los intérpretes, máquinas virtuales y capas de compatibilidad con otros ecosistemas pueden mantenerse **100% desacoplados del firmware Flash de CBDos**, viviendo en la MicroSD como módulos `.cbx` cargados bajo demanda:

```
Firmware Flash (CBDos) ──► Solo expone cbdos_abi.h + cargador .cbx
                             │
                             ├── /sd/cbdos/apps/*.cbx                → Apps nativas CBDos
                             ├── /sd/cbdos/runtimes/wasm.cbx         → Apps .wasm (sandboxing estricto, portable P4/S3)
                             ├── /sd/cbdos/runtimes/lua.cbx          → Scripts Lua externos
                             ├── /sd/cbdos/runtimes/micropython.cbx  → Apps Python nativas + compat opcional `mpos/`
                             └── /sd/cbdos/runtimes/papp_runner.cbx  → Adaptador opcional para apps `.papp` (P4 Launcher)
```

### Consideraciones por ecosistema
* **WebAssembly (`WAMR` / `wasm3` en `.cbx`):** Opción recomendada cuando se requiere **aislamiento real (sandboxing)** y ejecución de código de terceros no confiable. Un módulo `.wasm` solo puede interactuar con el exterior a través de las *host-functions* autorizadas por el sistema de permisos, y el mismo bytecode `.wasm` puede ejecutarse tanto en ESP32-P4 como en ESP32-S3 (en S3 el runtime reside en Flash y el bytecode/heap en PSRAM).
* **MicroPython (`.cbx` + capa opcional `mpos/`):** Compilado como port *embed/minimal* contra `cbdos_abi.h` (con bindings `lvgl` puenteados a `LVG`). Las apps de MicroPythonOS escritas en Python + LVGL puro pueden ejecutarse mediante un paquete adaptador `mpos/` en Python separado en la MicroSD (`/sd/cbdos/compat/mpos/`). Los módulos C nativos precompilados para otra arquitectura (ej. Xtensa) no son compatibles sin recompilar.
* **Apps de `ESP32_P4_Launcher` (`.papp` vía `papp_runner.cbx`):** Se ofrece únicamente como capa opcional de compatibilidad traduciendo `papp_abi.h` (`PAP2`) hacia `cbdos_abi.h` (incluyendo el paso por los proxies de permisos de CBDos). **Aviso de responsabilidad:** al ser binarios nativos externos desarrollados por terceros, CBDos solo ofrece la opción de ejecutarlos; una vez el usuario acepta ejecutar una app `.papp`, corre estrictamente bajo su propio riesgo y responsabilidad.

---

## 10. Seguridad y Aislamiento de Hardware (PMP en ESP32-P4 vs. WASM)

| Nivel de Aislamiento | Mecanismo | Alcance y Límites |
| :--- | :--- | :--- |
| **Nivel 1 — Proxies de ABI (Base)** | Tabla de imports + wrappers de permisos (`cbdos_abi.h`). | Controla permisos, privacidad (`HeaderBar`), path-jailing y revocación en caliente para apps bien comportadas (`.cbx`, `.papp`, scripts). Sin aislamiento de memoria hardware, un binario nativo malicioso podría intentar acceder directamente a memoria o registros MMIO. |
| **Nivel 2 — Sandboxing por Software (WASM)** | Memoria lineal acotada + validación de bytecode (`WAMR` / `wasm3`). | **Aislamiento estricto** sin complejidad de kernel: una app `.wasm` no puede leer ni escribir memoria del SO ni tocar registros MMIO directamente; solo llama a las funciones autorizadas por permisos. Recomendado para plugins y apps de terceros no confiables. |
| **Nivel 3 — PMP Hardware RISC-V (Fase Futura en P4)** | *Physical Memory Protection* (PMP) + ejecución de apps en `U-mode` (modo usuario). | El núcleo RISC-V del ESP32-P4 cuenta con registros PMP en hardware que permiten definir regiones de memoria con permisos `R/W/X` por tarea. Ejecutando la app en `U-mode` con reglas PMP, el silicio bloquea con una excepción (*Access Fault*) cualquier acceso no autorizado a Flash del SO, SRAM del kernel o registros MMIO (I2S, Wi-Fi, bóveda), obligando a pasar por syscalls (`ecall`) hacia la ABI en `M-mode`. |
