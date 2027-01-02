# Especificación: Motor de Shell en `core/` y Terminal Unificada

**Estado:** Propuesta para aprobación  
**Ámbito:** `core/` (agnóstico a plataforma), `apps/main/terminal/`, `bsp/` (ESP32-S3 JC3248, ESP32-P4 JC4880, ESP32-P4 v3 JC1060P470)  
**Fecha:** 2027-01-01  

---

## 1. Propósito y Motivación

El despachador actual `cbdos::cli` (`core/src/system/system_cli.cpp`) nació como una consola de depuración por puerto serie. Con el crecimiento del sistema se fue extendiendo para cubrir operaciones reales (cámara, RTC, SDR, Lua, capturas de pantalla, comandos de radio/USB), lo que dejó al descubierto sus limitaciones: coincidencia plana de prefijos, ausencia de `argc/argv` con comillas, falta de estado de sesión (`cwd`, variables, historial), imposibilidad de encadenar comandos o ejecutar scripts y ejecución síncrona.

El objetivo de esta especificación es evolucionar `cbdos::cli` hacia una **Shell real agnóstica al transporte** en `core/`, capaz de dar servicio de forma uniforme a:
- La consola serie USB local de depuración.
- La app `Terminal` del SO (como sesión local por defecto).
- Scripts del sistema (`.sh` / `.cbdsh`) y automatizaciones invocadas desde Lua.
- Sesiones remotas interactivas (SSH y, en Fase 3, ESP-NOW / LoRa sobre `MeshEngine`).

### ¿Por qué Shell antes que una ABI binaria?
Una capa Shell basada en texto y flujos (`ITerminalStream`) desacopla herramientas, scripts, aplicaciones Lua, SSH y enlaces de radio **sin depender de layouts de memoria, mangling de C++ ni versiones de structs internos**. Mientras una ABI binaria exige sincronización estricta de compilación y firma de llamadas, la Shell ofrece:
1. **Estabilidad de contrato:** un comando con `argv` y salida estándar funciona igual entre versiones y entre arquitecturas (Xtensa S3 y RISC-V P4).
2. **Componibilidad inmediata:** pipes, redirecciones y scripts reutilizan los mismos comandos del SO y del hardware real.
3. **Transporte intercambiable:** el mismo motor corre sobre UART, LVGL (`TerminalDisplay`), SSH o tramas fragmentadas de ESP-NOW/LoRa.
4. **Complementariedad:** la ABI binaria puede construirse después para rutas críticas de alto rendimiento (gráficos, audio, DSP), mientras la Shell cubre control, orquestación y administración del SO.

---

## 2. Estado Actual Auditado

| Componente | Ruta | Situación actual |
| :--- | :--- | :--- |
| **Emulador VT100/ANSI** | `core/src/ui/components/terminal/TerminalDisplay.hpp` | Implementación real basada en `libvterm` (colores, cursor, scrollback de 2000 líneas, `getCols()`/`getRows()`). |
| **Abstracción de flujos** | `core/include/cbdos/terminal_stream.hpp` | Interfaz `ITerminalStream` con callbacks `onDataAvailable` y `onStateChanged`. Hoy solo tiene `SerialStreamAdapter` y `SshStreamAdapter`. |
| **App Terminal** | `apps/main/terminal/TerminalView.cpp` | Solo permite `Serial` o `SSH`. Usa `TerminalCommandBar` orientada a envío por líneas y mantiene un `m_pollTimer` de 30 ms. |
| **CLI del sistema** | `core/include/cbdos/system_cli.hpp`, `core/src/system/system_cli.cpp` | Despachador plano por prefijos (`registerCommand`, `dispatch`) con `CommandContext { write, isAborted }`. Consumido por `bsp/esp32_p4_jc4880/hal/hal_console_p4.cpp`, `bsp/esp32_p4_v3/hal/hal_console_p4.cpp`, `bsp/esp32_s3_jc3248/src/main.cpp` y `core/src/services/sdr/sdr_cli.cpp`. |
| **Malla (ESP-NOW / radio)** | `core/include/cbdos/mesh/mesh_engine.hpp`, `mesh_types.hpp` | Fragmentación/reensamblado automático (`MAX_CHUNK_PAYLOAD = 240`) y registro de servicios con `registerServiceHandler(ServiceId, cb)`. |
| **Almacenamiento** | `core/include/cbdos/storage.hpp` | API agnóstica `cbdos::storage` (`listDir`, `fileExists`, `readFile`, `writeFile`, `deleteFile`, `copyFile`, `makeDir`). |
| **Motor Lua** | `core/src/services/lua/LuaEngine.hpp` | Ejecución de strings y archivos `.lua` con `setPrintCallback`. |

---

## 3. Arquitectura Objetivo (5 Capas)

```mermaid
flowchart TD
    subgraph L4["Capa 4: UI / Clientes"]
        TV["TerminalView + TerminalCommandBar\n(modo línea y modo raw/interactivo)"]
        UART["Consola USB-Serial (BSP S3 / P4 / P4 v3)"]
        LUA_APP["Scripts / Apps Lua"]
    end

    subgraph L3["Capa 3: Adaptadores ITerminalStream"]
        LS["LocalShellStreamAdapter"]
        SS["SerialStreamAdapter"]
        SSH["SshStreamAdapter"]
        MS["MeshShellStreamAdapter (Fase 3)"]
    end

    subgraph L2["Capa 2: Compatibilidad y Puentes"]
        CLI_COMPAT["cbdos::cli::registerCommand / dispatch\n(CBDOS:VERSION, CBDOS:BOOTLOADER)"]
        LUA_BRIDGE["Puente bidireccional Lua\n(lua <-> shell.exec)"]
    end

    subgraph L1["Capa 1: Motor de Shell en core/ (C++ puro)"]
        SE["ShellEngine"]
        SP["ShellParser\n(argv, comillas, $, ;, &&, |, >, >>)"]
        SES["ShellSession\n(cwd, env, $?, history, scriptDepth)"]
        FS["cbdos::storage + Built-ins"]
    end

    subgraph L5["Capa 5: Transporte Remoto por Radio (Fase 3)"]
        MESH["MeshEngine\nServiceId::RemoteShell (ESP-NOW / LoRa)"]
    end

    TV --> LS
    TV --> SS
    TV --> SSH
    TV --> MS
    UART --> CLI_COMPAT
    LUA_APP --> LUA_BRIDGE
    LS --> SE
    CLI_COMPAT --> SE
    LUA_BRIDGE --> SE
    SE --> SP
    SE --> SES
    SE --> FS
    MS <--> MESH
    MESH <--> SE
```

### Descripción por capas
1. **Capa 1 — Motor de Shell (`core/`):** `ShellEngine`, `ShellSession` y `ShellParser` en C++ puro, sin dependencias de LVGL ni ESP-IDF.
2. **Capa 2 — Compatibilidad y Puentes:**
   - Conserva al 100% la firma y comportamiento de `cbdos::cli::registerCommand` y `cbdos::cli::dispatch`.
   - Mantiene máxima prioridad para `CBDOS:VERSION` y `CBDOS:BOOTLOADER` (requeridos por el flasheador web).
   - Puente bidireccional con `LuaEngine`: ejecutar expresiones/scripts Lua desde la shell (`lua ...`) y exponer `shell.exec(...)` a Lua para reutilizar comandos del SO sin duplicar bindings.
3. **Capa 3 — Adaptadores `ITerminalStream` y *stream handoff*:**
   - Se añade `LocalShellStreamAdapter` (y en Fase 3 `MeshShellStreamAdapter`).
   - Los comandos interactivos lanzados desde la shell local (`ssh <alias>`, `serial <puerto>`, `mesh sh <nodo>`) pueden solicitar un *stream handoff* para ceder el control de entrada/salida en la misma sesión de `TerminalView`, recuperando la shell al cerrar la sesión remota.
4. **Capa 4 — Mejoras de `TerminalView` y `TerminalCommandBar`:**
   - Modo interactivo/raw carácter a carácter (necesario para SSH, `vim`, `htop`, prompts de contraseña, `Tab` y flechas).
   - Teclas rápidas táctiles: `Tab`, `Esc`, `Ctrl+C`, `Ctrl+D`, `Ctrl+L`, `↑`/`↓` (historial).
   - Perfiles SSH guardados (alias, host, usuario, puerto; credenciales en Vault).
   - Eliminación del polling de 30 ms (`m_pollTimer`), pasando a actualización reactiva disparada por `onDataAvailable` de `ITerminalStream`.
5. **Capa 5 — Shell Remota sobre Mesh (Fase 3):**
   - Nuevo `ServiceId::RemoteShell` en `core/include/cbdos/mesh/mesh_types.hpp` sobre `MeshEngine`.
   - **Seguridad obligatoria:** deshabilitada por defecto hasta que el usuario la active explícitamente y configure un token/clave precompartida o permiso explícito. No se aceptarán comandos remotos anónimos por radio.

---

## 4. Diseño Técnico Detallado de Fase 1 (`ShellEngine`)

### 4.1 Contratos C++ propuestos (`core/include/cbdos/shell.hpp`)

```cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace cbdos {
namespace shell {

using OutputWriter = std::function<void(const std::string& chunk)>;
using AbortCheck   = std::function<bool()>;

class ShellSession {
public:
    std::string cwd = "/sdcard";
    std::unordered_map<std::string, std::string> env;
    int lastExitCode = 0;
    std::vector<std::string> history;
    uint8_t scriptDepth = 0;

    static constexpr size_t MAX_HISTORY = 32;
    void pushHistory(const std::string& line);
    std::string resolvePath(const std::string& inputPath) const;
};

struct ShellContext {
    OutputWriter writeOut;
    OutputWriter writeErr;
    AbortCheck isAborted;
    ShellSession* session = nullptr;
    std::string stdinData; // Contenido canalizado por pipe '|'
    int exitCode = 0;

    void print(const std::string& s) { if (writeOut) writeOut(s); }
    void error(const std::string& s) { if (writeErr) writeErr(s); else if (writeOut) writeOut(s); }
};

using ShellHandler = std::function<int(const std::vector<std::string>& argv, ShellContext& ctx)>;

struct ShellCommand {
    std::string name;
    std::string summary;
    std::string usage;
    ShellHandler handler;
};

class ShellEngine {
public:
    static ShellEngine& getInstance();

    void init();
    void registerCommand(const ShellCommand& cmd);
    const std::vector<ShellCommand>& getCommands() const;

    // Ejecuta una línea completa (soporta ;, &&, |, >, >>, #, $VAR)
    int executeLine(ShellSession& session, const std::string& line, ShellContext& ctx);

    // Ejecuta un archivo de script (.sh / .cbdsh) desde cbdos::storage
    int executeScriptFile(ShellSession& session, const std::string& path, ShellContext& ctx);

    // Permite delegar en comandos registrados por la API legacy cbdos::cli
    void setLegacyCliFallback(std::function<bool(const std::string& line, const OutputWriter& out, const AbortCheck& abort)> fn);
};

} // namespace shell
} // namespace cbdos
```

### 4.2 Gramática del `ShellParser`
- **Comentarios:** `#` fuera de comillas ignora el resto de la línea.
- **Tokenización `argc/argv`:**
  - Separación por espacios y tabuladores.
  - Comillas simples `'...'`: texto literal sin expansión de variables ni escapes.
  - Comillas dobles `"..."`: permite espacios y expansión de `$VAR`, `${VAR}` y `$?`.
  - Barra invertida `\`: escapa el siguiente carácter fuera de comillas simples.
- **Expansión de variables:** `$VAR`, `${VAR}` y `$?` (`session.lastExitCode`).
- **Encadenamiento y control:**
  - Secuencia `;`: ejecuta el siguiente segmento independientemente del código de salida anterior.
  - Condicional `&&`: ejecuta el siguiente segmento solo si el anterior devolvió `0`.
- **Pipe simple `|`:**
  - Captura la salida estándar del comando izquierdo en un buffer acotado y la entrega como `ctx.stdinData` al comando derecho.
- **Redirección de salida:**
  - `> ruta`: trunca/crea y escribe la salida estándar usando `cbdos::storage::writeFile`.
  - `>> ruta`: añade al contenido existente leyendo y reescribiendo de forma controlada mediante `cbdos::storage`.

### 4.3 Catálogo de comandos built-in (Fase 1)

| Categoría | Comandos | Notas |
| :--- | :--- | :--- |
| **Navegación y FS** | `pwd`, `cd`, `ls`, `cat`, `echo`, `mkdir`, `rm`, `cp` | Operan sobre `cbdos::storage` respetando `session.cwd` y rutas relativas/absolutas (`/sdcard`, `/flash`). |
| **Sesión y scripting** | `help`, `clear`, `env`, `set`, `unset`, `history`, `run` / `source`, `lua` | `run` / `source` ejecutan scripts `.sh`/`.cbdsh`; `clear` emite secuencia ANSI `\x1b[2J\x1b[H`. |
| **Compatibilidad legacy** | `status`, `info`, `temp`, `mem`, `uptime`, `cam`, `rtc`, `screenshot`, `screenrec`, `layout`, `sdr`, `ducky`, `usb`, `c3`, `tts` | Permanecen disponibles de forma transparente a través del puente `cbdos::cli` sin duplicar código ni romper los BSPs. |

### 4.4 Restricciones de recursos (multi-target ESP32-S3 y ESP32-P4)
- **Longitud máxima de línea:** `MAX_LINE_LENGTH = 512` bytes.
- **Profundidad máxima de scripts anidados:** `MAX_SCRIPT_DEPTH = 4` (evita recursión infinita entre scripts).
- **Límite de captura en pipes:** `8 KB` en ESP32-S3 / `32 KB` en ESP32-P4 (definido por macro de perfil). Al alcanzar el tope se trunca con aviso explícito en `writeErr` y nunca se agota el heap.
- **Historial acotado:** máximo `32` entradas por `ShellSession`.
- **Ejecución no bloqueante desde UI:** cuando la Shell se consuma desde `LocalShellStreamAdapter` en `TerminalView`, los comandos largos se despacharán en una tarea worker con `AbortCheck` real (`Ctrl+C`) para no bloquear LVGL ni la lectura táctil.
- **Honestidad de hardware:** ningún comando simulará dispositivos, archivos ni resultados. Si un archivo, periférico o transporte no está disponible, se devolverá error claro y código de salida distinto de `0`.

---

## 5. Plan de Implementación por Fases y Criterios de Verificación

### Fase 1 — Motor de Shell en `core/` + puente `cbdos::cli`
- **Archivos a crear/modificar (tras aprobación):**
  - Crear `core/include/cbdos/shell.hpp`
  - Crear `core/src/system/shell_parser.cpp` y `core/src/system/shell_engine.cpp` (built-ins + `ShellSession`)
  - Conectar `core/src/system/system_cli.cpp` para delegar en `ShellEngine` manteniendo intactas las prioridades `CBDOS:VERSION` y `CBDOS:BOOTLOADER` y el registro de comandos existente.
  - Añadir `shell.exec(...)` en `core/src/services/lua/LuaBridge.cpp` (opcional dentro de la misma fase o al cierre de Fase 1).
- **Criterios de verificación:**
  - Comandos existentes (`status`, `info`, `mem`, `help`, `CBDOS:VERSION`) siguen funcionando sin cambios por `/dev/ttyACM0`.
  - Funcionan comillas, `$VAR`, `$?`, `;`, `&&`, `>`, `>>`, `|` y `run` sobre almacenamiento real.
  - Compilación limpia en los targets activos cuando el usuario lo solicite (`esp32_p4_jc4880`, `esp32_s3_jc3248`, `esp32_p4_v3`).

### Fase 2 — `LocalShellStreamAdapter` y mejoras interactivas/SSH en `TerminalView`
- **Alcance:**
  - Implementar `LocalShellStreamAdapter : ITerminalStream` y abrir la app `Terminal` en la Shell local por defecto.
  - Añadir modo raw/interactivo tecla a tecla en `TerminalCommandBar` con teclas rápidas (`Tab`, `Esc`, `Ctrl+C`, `Ctrl+D`, `Ctrl+L`, `↑`/`↓`).
  - Añadir soporte de perfiles SSH guardados y *stream handoff* para `ssh <alias>` y `serial <puerto>`.
  - Reemplazar `m_pollTimer` (30 ms) en `TerminalView` por refresco reactivo vía `onDataAvailable`.
- **Criterios de verificación:**
  - La Terminal arranca con prompt local sin necesidad de abrir puerto serie.
  - SSH permite interacción completa con aplicaciones TUI y secuencias de control.
  - Cero polling de 30 ms cuando no hay tráfico entrante.

### Fase 3 — Shell Remota sobre Mesh (`ServiceId::RemoteShell`)
- **Alcance:**
  - Añadir `ServiceId::RemoteShell` en `core/include/cbdos/mesh/mesh_types.hpp` y handler en `MeshEngine`.
  - Incorporar comandos `mesh exec <nodo> <comando>` y `mesh sh <nodo>` (ESP-NOW / LoRa).
  - Implementar control de habilitación y autenticación por clave/token precompartido antes de ejecutar cualquier comando recibido por radio.
- **Criterios de verificación:**
  - Peticiones no autorizadas se rechazan y no ejecutan comandos.
  - `mesh exec` y `mesh sh` ejecutan y devuelven salida fragmentada real entre dos nodos físicos.
