# Especificación de Referencia Futura: Aislamiento por Hardware (PMP RISC-V en ESP32-P4) y Sandboxing con WebAssembly (WASM)

**Estado:** Referencia Arquitectónica para Fases Futuras  
**Plataforma Principal:** ESP32-P4 (`bsp/esp32_p4_jc4880`, RISC-V dual-core con PMP hardware)  
**Plataforma Secundaria (WASM):** ESP32-S3 (`bsp/esp32_s3_jc3248`, runtime en Flash + bytecode/heap en PSRAM)  
**Documento Padre:** [`specs/architecture/especificacion_abi_cbdos_y_cargador_psram.md`](especificacion_abi_cbdos_y_cargador_psram.md)

---

## 1. Propósito

Documentar cómo evolucionar el ecosistema de aplicaciones dinámicas de CBDos hacia un modelo de **aislamiento real y permisos estrictos** (similar a un sistema operativo moderno tipo Linux/Android), combinando dos mecanismos complementarios:

1. **Sandboxing por Software con WebAssembly (WASM):** Aislamiento estricto inmediato sin modificar el kernel FreeRTOS, multi-lenguaje y portable entre ESP32-P4 y ESP32-S3.
2. **Aislamiento por Hardware con PMP RISC-V (`U-mode` / `M-mode`):** Protección enforced por silicio para binarios nativos `.cbx` en el ESP32-P4, conteniendo fallos de memoria y obligando a toda app a pasar por syscalls (`ecall`) verificadas por permisos.

> **Principio clave de continuidad:** Como las aplicaciones nativas de CBDos solo se comunican con el sistema a través de `cbdos_abi.h` (vía `cbdos_sdk_bridge.cpp`), pasar de llamadas directas en PSRAM a llamadas aisladas por `ecall` + PMP en el futuro **no requiere reescribir las aplicaciones**, solo actualizar la implementación interna del bridge y del cargador.

---

## 2. PMP Hardware en ESP32-P4 (RISC-V Physical Memory Protection)

### 2.1 ¿Qué es el PMP?
El **PMP (*Physical Memory Protection*)** es un periférico estándar de la arquitectura RISC-V integrado directamente en los núcleos del ESP32-P4 (análogo a una MPU en ARM Cortex-M). Permite al núcleo en modo privilegiado (**`M-mode`**, donde corre CBDos/FreeRTOS) definir regiones físicas de memoria y asignarles permisos **`R` (lectura)**, **`W` (escritura)** y **`X` (ejecución)** para el código que corre en modo usuario (**`U-mode`**).

* **Registros hardware:** `pmpcfg0`–`pmpcfg3` (permisos `R/W/X`, modo de direccionamiento `TOR` / `NA4` / `NAPOT`, bit de bloqueo `L`) y `pmpaddr0`–`pmpaddr15` (hasta 16 entradas PMP en el núcleo RISC-V del P4).
* **Comportamiento ante violación:** Si una tarea en `U-mode` intenta leer, escribir o ejecutar fuera de las regiones permitidas, el hardware dispara de inmediato una excepción síncrona (`mcause`: *Instruction Access Fault*, *Load Access Fault* o *Store/AMO Access Fault*) antes de que la instrucción surta efecto.

### 2.2 ¿Qué se puede hacer con PMP en CBDos?
Con PMP + `U-mode` + `ecall` se puede construir un modelo de aislamiento tipo mini-kernel POSIX/Android:

1. **Aislamiento de memoria por aplicación:** Cada app `.cbx` solo recibe permisos `R/X` sobre su código/rodata en PSRAM y `R/W` sobre su segmento `.data`/`.bss`, su heap y su stack. No puede leer ni corromper la SRAM del kernel ni de otras apps.
2. **Protección de secretos y bóveda:** Las claves criptográficas, credenciales Wi-Fi y estructuras de la bóveda (`Vault`) quedan fuera de las regiones PMP de la app, haciéndolas físicamente ilegibles desde `U-mode`.
3. **Bloqueo real de periféricos (MMIO):** Todo el rango de registros de periféricos (I2S/micrófono, cámara, USB, Wi-Fi/SDIO, Flash, GPIO) queda inaccesible desde `U-mode`. Ninguna app puede saltarse el gestor de permisos leyendo registros de hardware directamente.
4. **Permisos estrictos vía syscalls (`ecall`):** La única puerta de comunicación con el exterior es la instrucción RISC-V `ecall`, que transfiere el control a CBDos en `M-mode`, donde el gestor de permisos valida si la app tiene autorización (ej. `MIC`, `AUDI`, `NET`, `FS`) antes de ejecutar la operación.
5. **Contención de crashes (sin reiniciar el dispositivo):** Un puntero nulo, desbordamiento de stack o acceso ilegal de una app genera un *Access Fault* capturado por CBDos. El SO termina únicamente la tarea de la app, libera sus recursos con el `ResourceTracker` y devuelve al usuario al Shell/Dashboard sin provocar un *Guru Meditation* global.

### 2.3 Diferencias honestas frente a Linux (PMP vs. MMU)

| Característica | Linux (MMU) | ESP32-P4 (PMP) |
| :--- | :--- | :--- |
| **Espacio de direcciones** | Virtual paginado por proceso (4 KB). | Físico plano (las direcciones visibles son las reales en PSRAM/SRAM). |
| **Número de regiones** | Prácticamente ilimitado (tablas de páginas). | Fijo en hardware (16 entradas PMP; varias reservadas para el sistema/stack/heap/código de la app). |
| **Alineación** | Por página (4 KB). | Modo `NAPOT` requiere tamaño potencia de 2 y alineación a ese tamaño; modo `TOR` permite rangos arbitrarios usando 2 entradas. |
| **Aislamiento de seguridad** | Completo. | Completo para memoria y MMIO si las reglas PMP cubren correctamente la app y se validan los punteros en `ecall`. |

### 2.4 Arquitectura de Implementación Futura (`U-mode` + `ecall`)

```
┌──────────────────────────────────────────────────────────┐
│  App .cbx en PSRAM — ejecutando en U-mode                │
│  Regiones PMP permitidas:                                │
│   [1] Código/Rodata app (PSRAM): R + X                   │
│   [2] Data/BSS/Heap app (PSRAM): R + W                   │
│   [3] Stack de la tarea:         R + W                   │
│   [Todo lo demás: Kernel, Vault, MMIO] -> BLOQUEADO      │
│                                                          │
│  cbdos_sdk_bridge.cpp -> invoca `ecall` (syscall_id,args)│
└───────────────────────────┬──────────────────────────────┘
                            │ Trap hardware (mcause = 8: U-mode ecall)
┌───────────────────────────▼──────────────────────────────┐
│  CBDos Kernel en Flash/SRAM — ejecutando en M-mode       │
│  1. Validar syscall_id y permisos de la app              │
│  2. Pointer-bounds check: verificar que TODO puntero     │
│     pasado en args[] caiga dentro de la RAM de la app    │
│     (evita ataques Confused Deputy)                      │
│  3. Ejecutar proveedor real (`cbdos::*`) + proxies       │
│  4. Actualizar indicadores (`HeaderBar` MIC/NET)         │
│  5. Retornar resultado a U-mode (`mret`)                 │
└──────────────────────────────────────────────────────────┘
```

#### Requisitos técnicos clave al implementarlo
* **Context Switch de FreeRTOS:** En cada cambio de tarea hacia/desde una app `U-mode`, el scheduler debe reprogramar las entradas PMP correspondientes a esa app (referencia técnica: arquitectura *ESP-Privilege-Separation* de Espressif y *FreeRTOS-MPU*).
* **Validación de punteros en `M-mode` (*Confused Deputy*):** Si una app en `U-mode` llama a `CFST->readFile(path, buf, len)`, el handler en `M-mode` **debe verificar** que `path` y `[buf, buf + len)` pertenezcan a la región de memoria de esa app antes de escribir datos en `buf`; de lo contrario, la app podría engañar al kernel para sobrescribir memoria del propio kernel.
* **Stack separado de kernel:** Cada tarea `U-mode` necesita un stack de usuario (accesible por PMP) y un stack de kernel (solo `M-mode`) para atender traps e interrupciones sin que la app pueda corromper el estado del manejador de excepciones.
* **Nota sobre apps `.papp` de `ESP32_P4_Launcher`:** Las apps externas `.papp` pueden ofrecerse mediante `papp_runner.cbx` con proxies de permisos ABI, dejando claro al usuario que son binarios externos ejecutados bajo su propia responsabilidad.

---

## 3. Sandboxing con WebAssembly (WASM) en PSRAM

### 3.1 ¿Por qué WASM para aislamiento inmediato?
WebAssembly ofrece **aislamiento estricto por diseño de software** sin necesidad de modificar FreeRTOS ni gestionar `U-mode`/PMP:

* **Memoria lineal acotada:** Cada módulo `.wasm` solo ve un único bloque contiguo de memoria lineal (ej. 256 KB – 4 MB asignados en PSRAM vía `CMEM`). Cualquier acceso fuera de rango es detenido por la máquina virtual antes de tocar memoria real.
* **Cero acceso a punteros físicos ni MMIO:** El código `.wasm` no puede construir punteros a direcciones arbitrarias del ESP32-P4 ni acceder a registros de hardware.
* **Modelo de capacidades puro (*Host Functions*):** Un módulo `.wasm` nace completamente aislado (no puede ni imprimir texto ni abrir archivos ni usar red). Solo puede invocar las *host functions* que el runtime `wasm.cbx` le registre explícitamente tras consultar el Gestor de Permisos de CBDos.
* **Multi-lenguaje:** Permite desarrollar apps y plugins seguros en **Rust, C, C++, Zig, TinyGo o AssemblyScript**, compilando a un único binario `.wasm`.
* **Portabilidad P4 + S3:** El mismo archivo `.wasm` corre tanto en **ESP32-P4** (RISC-V) como en **ESP32-S3** (Xtensa):
  * En **ESP32-P4:** El runtime (`wasm.cbx`) vive en la MicroSD y se carga en PSRAM bajo demanda; el módulo `.wasm` y su memoria lineal viven en PSRAM.
  * En **ESP32-S3:** El runtime reside en Flash (porque el S3 no ejecuta código nativo desde PSRAM), mientras que el bytecode `.wasm` y su memoria lineal corren en PSRAM.

### 3.2 Motores WASM recomendados para CBDos

| Motor | Tamaño aprox. (`.cbx`) | Rendimiento | Ventajas para CBDos |
| :--- | :--- | :--- | :--- |
| **WAMR (*WebAssembly Micro Runtime*) — Fast Interpreter** | ~250–350 KB | Muy alto en P4 (400 MHz) | Estándar de industria (Bytecode Alliance), soporte oficial para ESP-IDF/RISC-V, soporte WASI, límites de memoria y gas/timeout para evitar bucles infinitos. |
| **wasm3** | ~80–150 KB | Bueno (intérprete threaded-code) | Extremadamente ligero en Flash/PSRAM y trivial de compilar contra `cbdos_abi.h` en C puro. |

> **Optimización en P4:** Al compilar `wasm.cbx`, ubicar el bucle principal de despacho del intérprete en la sección `.cbx_fast` (SRAM interna) para minimizar misses de caché PSRAM.

### 3.3 Integración de WASM con Permisos y LVGL de CBDos
1. El usuario abre `/sd/cbdos/wasm_apps/agente_ia.wasm` (con su manifiesto `app.json` declarando permisos `mic`, `audio`, `net`).
2. CBDos valida permisos (modal LVGL si aún no fueron concedidos) y arranca `wasm.cbx` pasándole la máscara de capacidades aprobadas.
3. `wasm.cbx` registra **únicamente** las *host functions* permitidas:
   * Si tiene permiso `mic` → registra `cbdos_mic_open` / `cbdos_mic_read` (envueltas en el proxy que activa el indicador de micrófono en `HeaderBar`).
   * Si tiene permiso `net` → registra `cbdos_http_request` / `cbdos_ws_*` (opcionalmente filtradas por dominio).
   * Si tiene permiso `fs` → registra `cbdos_fs_*` confinadas con *path-jailing* a `/sd/cbdos/data/<app_id>/`.
   * UI → expone puente seguro hacia `CLVG` / `CDIS` (handles opacos de widgets o framebuffer propio dentro de la memoria lineal de la app).
4. **Protección contra cuelgues (Watchdog / Fuel):** En WAMR se puede activar terminación cooperativa o límite de ejecución para detener una app `.wasm` atrapada en un bucle infinito y liberar toda su memoria lineal en PSRAM limpiamente.

---

## 4. Hoja de Ruta Sugerida (Cuando se Retome este Tema)

1. **Etapa A — Base `.cbx` y Permisos por ABI (Prerrequisito):**
   * Completar el cargador `.cbx` en PSRAM y el Gestor de Permisos + Proxies (`MIC` en `HeaderBar`, *path-jailing* en `CFST`, revocación en caliente).
2. **Etapa B — Sandboxing Real con `wasm.cbx` (Alto impacto, menor complejidad):**
   * Compilar `WAMR` (Fast Interpreter) o `wasm3` como app `.cbx` en PSRAM.
   * Definir el conjunto mínimo de *host functions* (`cbdos_wasm_abi`) conectadas a los proxies de permisos.
   * Validar con una app de prueba en C/Rust compilada a `.wasm` (ej. cliente HTTP/audio o herramienta de UI con permisos controlados).
3. **Etapa C — Aislamiento Hardware PMP + `U-mode` en ESP32-P4 (Nivel Kernel):**
   * Estudiar la integración de PMP sobre el port RISC-V de FreeRTOS en ESP-IDF (`bsp/esp32_p4_jc4880`).
   * Implementar el handler `ecall` en `M-mode` con *pointer-bounds checking* y stack de kernel dedicado.
   * Adaptar `cbdos_sdk_bridge.cpp` para emitir `ecall` en lugar de saltos directos por puntero, habilitando aislamiento por silicio para apps nativas `.cbx` sin modificar su código fuente.
