# Propuesta: LP Core como Coprocesador de Utilidades y Orquestador de Memoria (SRAM ↔ PSRAM)

**Documento:** `specs/proposals/proposal_lp_core_coprocessor_and_memory_orchestrator.md`  
**Fecha:** 30 de diciembre de 2026  
**Estado:** Borrador / Concepto para Prueba de Concepto (PoC)  
**Target principal:** ESP32-P4 (`bsp/esp32_p4_v3` / `JC1060P470C`, `bsp/esp32_p4_jc4880`)  
**Relacionado:** [plan_homologacion_lvgl_psram_pool_p4_s3.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/architecture/plan_homologacion_lvgl_psram_pool_p4_s3.md) (pool LVGL/Lua en PSRAM y `CONFIG_SPIRAM_XIP_FROM_PSRAM`)  
**Nota multi-target:** En ESP32-S3 (`bsp/esp32_s3_jc3248`) el coprocesador ULP-RISC-V tiene aún menos recursos; toda API de servicio en `core/` debe degradar con elegancia cuando el soporte LP esté deshabilitado.

---

## 1. Objetivo y Motivación

Evaluar si el **LP Core** (núcleo RISC-V de bajo consumo @ ~40 MHz) del ESP32-P4 puede operar en **tiempo activo** (no solo durante *sleep*) como un **coprocesador residente de utilidades genéricas**, coordinado mediante un canal de memoria compartida con un **daemon en los HP Cores**.

Adicionalmente, abordar la necesidad real detrás de la idea de un "recolector/gestor de memoria": **evitar picos y agotamiento de SRAM interna** (`MALLOC_CAP_INTERNAL`) descargando cachés o moviendo buffers no críticos a **PSRAM** (32 MB) y restaurándolos bajo demanda.

---

## 2. Capacidades y Límites Reales del Hardware (ESP32-P4 LP Core)

| Aspecto | LP Core (ESP32-P4) | Implicación de diseño |
| :--- | :--- | :--- |
| **Frecuencia** | ~40 MHz (RV32IMC) | Ideal para tareas periódicas ligeras y deterministas; no apto para cómputo pesado. |
| **Memoria propia** | 32 KB LP SRAM (compartida con HP Cores) | Suficiente para firmware compacto + *ring buffer* / *mailbox* IPC. |
| **Acceso a PSRAM** | **No** tiene acceso directo al controlador PSRAM / caché L2 | No puede leer ni reubicar objetos de PSRAM por sí mismo. |
| **Control de HP Cores** | Interrupción LP→HP y reset/watchdog del sistema | Puede avisar, despertar o recuperar el sistema si los HP Cores se bloquean. |
| **Periféricos LP** | LP_GPIO, LP_I2C, LP_UART, LP_SPI, ADC/sensores LP, temporizadores | Puede hacer *offload* real de E/S sin despertar o distraer a los HP Cores. |

> **Conclusión clave — Modelo Gerente (LP Core) vs Ejecutor (HP Core):**  
> El LP Core **no** necesita mover bytes ni acceder a PSRAM directamente. Su valor real está en operar como **gerente / motor de políticas** (mantiene en LP SRAM la tabla de apps abiertas, tiempos de inactividad, prioridades y métricas, evalúa reglas y emite órdenes compactas por buzón + IRQ), mientras que el **HP Core actúa como ejecutor** (obedece `CMD_EVICT_CACHE`, `CMD_SPILL_TO_PSRAM` o `CMD_CLOSE_IDLE` sobre sus propios heaps y callbacks).

---

## 3. Arquitectura Propuesta: `LP Mailbox` + `HP Daemon`

```text
┌───────────────────────────────────┐        LP SRAM (32 KB compartida)       ┌───────────────────────────────────┐
│          HP Cores (400 MHz)       │ ◄────────────────────────────────────► │         LP Core (40 MHz)          │
│                                   │   • Ring Buffer de comandos HP→LP      │                                   │
│  ┌─────────────────────────────┐  │   • Ring Buffer de eventos  LP→HP      │  ┌─────────────────────────────┐  │
│  │   LPBridgeDaemon (FreeRTOS) │  │   • Tabla de telemetría / heartbeat   │  │   Micro-kernel / Scheduler  │  │
│  └──────────────┬──────────────┘  │   • Flag de caja negra (crash info)    │  └──────────────┬──────────────┘  │
│                 │                 │                                        │                 │                 │
│  ┌──────────────▼──────────────┐  │         IRQ cruzada HP ◄──► LP         │  ┌──────────────▼──────────────┐  │
│  │  MemoryPressureManager      │  │                                        │  │  Módulos de Utilidad LP     │  │
│  │  (SRAM interna ◄──► PSRAM)  │  │                                        │  │  • Watchdog / Blackbox      │  │
│  └─────────────────────────────┘  │                                        │  │  • Cron / Timers precisos   │  │
└───────────────────────────────────┘                                        │  │  • Offload I2C/UART/ADC/PWM │  │
                                                                             │  │  • Filtros / Contadores     │  │
                                                                             └───────────────────────────────────┘
```

### 3.1. Protocolo IPC en LP SRAM
- **Estructura fija en `lp_shared_state_t`:**
  - `magic` + `version` (validación tras reinicio).
  - `hp_heartbeat_seq` / `lp_heartbeat_seq` (contadores monotónicos).
  - `hp_to_lp_ring` (comandos compactos: `CMD_PING`, `CMD_SET_POLL_MS`, `CMD_SET_THRESHOLD`, `CMD_ADD_TIMER`, `CMD_GET_STATS`).
  - **`lp_to_hp_ring` (órdenes del gerente y eventos):** `CMD_EVICT_CACHE(app_id)`, `CMD_SPILL_TO_PSRAM(app_id)`, `CMD_CLOSE_IDLE(app_id)`, `EVT_HEARTBEAT_TIMEOUT`, `EVT_TIMER_FIRED`, `EVT_THRESHOLD_CROSSED`, `EVT_GPIO_EDGE`, `EVT_COUNTERS_SNAPSHOT`.
  - `crash_context` (último timestamp, último `view_id` o `task_tag` reportado antes de un cuelgue).
- **Cero polling agresivo:** el LP Core solo levanta IRQ hacia el HP Core cuando hay un evento en `lp_to_hp_ring`.

---

## 4. Utilidades Genéricas Candidatas para el LP Core (PoC)

Más allá del *watchdog* y el *deep sleep*, utilidades prácticas que sí aprovechan correr en un núcleo independiente:

1. **Supervisor / Watchdog con "Caja Negra" persistente:**
   - El daemon en HP envía su *heartbeat* y un `stage_tag` corto (ej. última vista/operación) cada 500 ms.
   - Si los HP Cores dejan de responder (deadlock LVGL, bloqueo de mutex, loop infinito), el LP Core sobrevive, persiste el `stage_tag` y el contador de eventos en LP SRAM, y fuerza un reinicio limpio. Al arrancar, CBDos lee la caja negra y la muestra/loguea.
2. **Motor de temporizadores y *Cron* ligero:**
   - Despacho de alarmas y tareas periódicas (sin crear decenas de timers en el hilo de LVGL ni depender de `esp_timer` cuando hay ráfagas de UI).
3. **Offload de E/S y muestreo determinista (pines LP):**
   - Lectura y filtrado (media móvil / histéresis / debounce) de sensores LP_I2C, lectura ADC de batería/temperatura, encoders rotatorios o botones físicos.
   - Entrega al HP Core únicamente **cambios significativos** (umbral superado) para reducir interrupciones y carga de CPU.
4. **Contadores / telemetría de baja latencia:**
   - Contadores de pulsos, tiempo de actividad de subsistemas o *bit-banging* lento/PWM determinista que no debe sufrir *jitter* cuando los HP Cores renderizan frames LVGL o transfieren DMA/SDIO.
5. **Monitoreo térmico / energético reactivo:**
   - Si la batería o temperatura cruzan un umbral crítico, el LP Core notifica al HP Core con prioridad alta para reducir brillo, pausar animaciones o preparar guardado seguro antes de corte.

---

## 5. ¿Puede el ESP32-P4 mover memoria de SRAM a PSRAM y regresarla?

**Sí, pero de forma cooperativa (con *handles* indirectos), no mediante *swap* transparente.**

### 5.1. Qué NO es posible (límite de arquitectura / C++)
- El ESP32-P4 **no** tiene paginación/swap de memoria virtual por hardware (estilo Linux).
- Ningún subsistema puede reubicar bloques arbitrarios detrás de **punteros crudos de C++** sin que la app se entere: cambiar la dirección invalidaría referencias vivas y causaría *use-after-free* o *panic*.

### 5.2. Qué SÍ es posible en el ESP32-P4 (ejecutado por el HP Core)
1. **Patrón `ManagedBuffer` / Handle indirecto (*Spill* ↔ *Promote*):**
   - La app guarda un `Handle` (id/estructura controladora) en vez de un puntero crudo.
   - **Spill (SRAM → PSRAM):** al recibir `CMD_SPILL_TO_PSRAM` del LP Core (o bajo presión de memoria), el ejecutor reserva un bloque en PSRAM (`MALLOC_CAP_SPIRAM`), copia los datos (`memcpy` / DMA), actualiza la referencia interna del handle (`location = PSRAM`) y libera la SRAM interna.
   - **Promote (PSRAM → SRAM):** cuando la app vuelve a primer plano o necesita acceso DMA/baja latencia (`lockInSram()`), el handle reserva SRAM interna, copia de vuelta desde PSRAM, actualiza el estado y libera la copia en PSRAM.
2. **Evicción cooperativa por ciclo de vida (`onHide()` / `onMemoryPressure()`):**
   - Las vistas en segundo plano liberan cachés grandes (thumbnails, listas paginadas, buffers de red/audio) o los vuelcan a PSRAM dejando solo metadata compacta, y los restauran en `onShow()`.
3. **Complemento con lo ya implementado en CBDos:**
   - Según [plan_homologacion_lvgl_psram_pool_p4_s3.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/architecture/plan_homologacion_lvgl_psram_pool_p4_s3.md), los pools de LVGL y Lua ya viven mayormente en PSRAM; por eso, el mecanismo *Spill / Promote* se enfoca específicamente en buffers activos de alto rendimiento o cachés de trabajo que sí necesitan SRAM interna (`MALLOC_CAP_INTERNAL`).

### 5.3. Niveles de presión y rol del LP Core
- **Métricas reportadas al LP Core** (en `lp_shared_state_t`): `sram_free_kb`, `largest_block_kb`, `psram_free_kb`, y tabla compacta de apps abiertas (`app_id`, `state`, `idle_ms`, `priority`).
- **Niveles decididos por el LP Core (gerente):**
  - `Normal`: operación estándar.
  - `Elevated`: ordena `CMD_EVICT_CACHE` / `CMD_SPILL_TO_PSRAM` a apps en segundo plano más antiguas (LRU).
  - `Critical`: ordena `CMD_CLOSE_IDLE` y liberación agresiva de cachés, pausando efectos animados.
- **Ejecutor en HP Core (`MemoryPressureManager`):** recibe la orden por IRQ desde `LPBridgeDaemon`, no evalúa reglas periódicas y se limita a invocar el callback / *spill* correspondiente.

---

## 6. Plan de Prueba de Concepto (PoC) para `JC1060P470C`

1. **Etapa 1 — Ping/Pong + Heartbeat (1-2 h):**
   - Habilitar proyecto LP Core mínimo en `bsp/esp32_p4_v3` que incremente `lp_heartbeat_seq` cada 100 ms en LP SRAM y responda a `CMD_PING` desde un comando CLI en HP Core.
   - **Métrica de éxito:** latencia de ida y vuelta HP→LP→HP < 2 ms, cero impacto en FPS de LVGL, estabilidad continua > 1 h.
2. **Etapa 2 — Caja Negra + Watchdog cooperativo:**
   - Exponer el último `view_name` / `heap_internal` en `lp_shared_state_t`.
   - Probar un cuelgue controlado en laboratorio y verificar que al reiniciar se recupera el contexto exacto del cuelgue.
3. **Etapa 3 — Una utilidad de offload real:**
   - Elegir una sola carga práctica (ej. cronómetro/debounce de entrada LP o monitoreo de batería/ADC con filtro de histéresis) y medir CPU ahorrada en HP Core.
4. **Criterio de descarte / decisión:**
   - Si el mantenimiento del binario LP + toolchain supera el beneficio medido frente a una tarea FreeRTOS en HP Core 1, mantener el LP Core únicamente para *sleep* + *watchdog* de caja negra.

---

## 7. Próximo Paso

Cuando se decida probar el concepto, comenzar exclusivamente por la **Etapa 1 (Ping/Pong en LP SRAM)** como experimento aislado en `bsp/esp32_p4_v3` sin acoplarlo aún a `core/` ni a `apps/`.
