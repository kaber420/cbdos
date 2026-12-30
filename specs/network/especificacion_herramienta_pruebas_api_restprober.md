# Especificación Técnica: Herramienta de Pruebas de API REST (RestProber)

**Documento:** `specs/network/especificacion_herramienta_pruebas_api_restprober.md`  
**Módulo:** `cbdos::network::restprober` & `cbdos::ui::RestProberView`  
**Estado:** ✅ Implementado y Validado Multi-Target (ESP32-P4 y ESP32-S3)  
**Fecha:** 14 de Octubre de 2026  
**Autor:** Antigravity Senior Embedded Systems Developer & kaber420  
**Ámbito:** `core/include/cbdos/http.hpp`, `core/src/network/`, `core/src/ui/views/`, BSPs ESP32-S3 y ESP32-P4  

---

## 1. Visión y Justificación del Proyecto

En el ecosistema de **CBDos** como estación táctica de campo y Cyberdeck, la interacción con servicios web y dispositivos de red local (IoT, domótica, routers, pasarelas, cámaras y microservicios) es una necesidad operativa recurrente.

Actualmente, diagnosticar o controlar un dispositivo mediante HTTP exige recurrir a una PC con herramientas pesadas como Postman o Insomnia, o utilizar la línea de comandos con `curl`.

**RestProber** (o *PocketPostman / MicroPostman*) introduce un cliente gráfico HTTP/REST completo, autónomo e interactivo, diseñado específicamente para interfaces táctiles en pantallas de 320x480 (ESP32-S3) y 480x800 (ESP32-P4) bajo **LVGL 9.5**.

### Objetivos Clave:
1. **Pruebas y Automatización Local:** Enviar peticiones HTTP arbitrarias (`GET`, `POST`, `PUT`, `DELETE`, `PATCH`, `HEAD`) a endpoints locales o remotos.
2. **Control de Dispositivos IoT:** Disparar webhooks, interactuar con APIs REST locales (Shelly, Tasmota, WLED, ESPHome, Home Assistant, Roku ECP).
3. **Inspección Rápida desde LAN Recon:** Enlace de un toque desde la tarjeta de cualquier host descubierto con puertos web abiertos (80, 443, 8080, 8060).
4. **Cero Bloqueo de UI (Arquitectura Asíncrona):** Todas las transacciones de red se ejecutan en segundo plano (Core 0), manteniendo la interfaz táctil fluida a 60 FPS (Core 1).
5. **Protección de Memoria Embebida:** Límites estrictos de búfer (Buffer Capping) para prevenir desbordamientos de heap (OOM) al recibir respuestas HTTP masivas.

---

## 2. Arquitectura del Sistema y Pureza de Capas

De acuerdo con las reglas de arquitectura de CBDos:
* **`core/` es agnóstico:** Cero dependencias directas de ESP-IDF (`esp_http_client.h`), Arduino (`HTTPClient.h`), sockets BSD o FreeRTOS nativo.
* **Extensión del contrato HAL `IHttpClient`:** Se expande la abstracción existente en [`core/include/cbdos/http.hpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/include/cbdos/http.hpp) para admitir verbos HTTP arbitrarios, cabeceras personalizadas y métricas de latencia.

```
┌────────────────────────────────────────────────────────────────────────┐
│                        CAPA 7: PRESENTACIÓN (UI)                       │
│                                                                        │
│   [ RestProberView (LVGL 9.5) ]         [ LanReconView (Enlace 1-tap) ]│
│   • Selector Verbo (GET/POST/...)       • Botón "Probar REST"          │
│   • URL Text Area + Teclado táctil                                     │
│   • TabView: Headers / Body / Response                                 │
└───────────────────────────────────┬────────────────────────────────────┘
                                    │ Solicita ejecución asíncrona
                                    ▼
┌────────────────────────────────────────────────────────────────────────┐
│                   CAPA 5-6: SERVICIOS CORE (Agnóstico)                 │
│                                                                        │
│   [ RestProberService (Singleton) ]                                    │
│   • Orquestación en tarea Core 0 ("rest_prober_task", 12KB stack)      │
│   • Control de timeouts, cancelación y sanitización de memoria         │
│   • Historial de peticiones en RAM (últimas 10)                        │
└───────────────────────────────────┬────────────────────────────────────┘
                                    │ Invocación vía interfaz abstracta
                                    ▼
┌────────────────────────────────────────────────────────────────────────┐
│                   CAPA HAL DE RED (`core/include/cbdos/`)              │
│                                                                        │
│   [ IHttpClient ] (Contrato C++17)                                     │
│   • HttpResponse execute(const HttpRequest& req)                       │
└───────────────────────────────────┬────────────────────────────────────┘
                                    │ Implementaciones en BSP
                                    ▼
┌────────────────────────────────────────────────────────────────────────┐
│                   CAPA DE SOPORTE DE HARDWARE (BSP)                    │
│                                                                        │
│   [ hal_http_p4.cpp (ESP-IDF) ]        [ hal_http_s3.cpp (Arduino) ]   │
│   • esp_http_client API                • HTTPClient / WiFiClient       │
│   • Conexión SSL/TLS opcional          • Manejo de cabeceras crudas    │
└────────────────────────────────────────────────────────────────────────┘
```

---

## 3. Modelo de Datos y Extensión de Contratos (`http.hpp`)

Se extiende [`core/include/cbdos/http.hpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/include/cbdos/http.hpp) para evolucionar de llamadas simples `get/post` a una estructura orientada a peticiones completas:

```cpp
namespace cbdos {
namespace http {

enum class HttpMethod {
    Get,
    Post,
    Put,
    Delete,
    Patch,
    Head
};

struct HttpHeader {
    std::string key;
    std::string value;
};

struct HttpRequest {
    HttpMethod method = HttpMethod::Get;
    std::string url;
    std::vector<HttpHeader> headers;
    std::string body;
    uint32_t timeoutMs = 8000;
    size_t maxBodyCaptureBytes = 32768; // Límite defensivo de 32 KB para evitar OOM
};

struct HttpResponse {
    int statusCode = 0;
    std::string statusText;
    std::vector<HttpHeader> headers;
    std::string body;
    uint32_t rttMs = 0;        // Tiempo total de ida y vuelta en milisegundos
    bool success = false;
    bool truncated = false;    // Indica si el cuerpo excedió maxBodyCaptureBytes
    std::string errorMessage;  // Detalle de fallo en caso de error de conexión/DNS
};

class IHttpClient {
public:
    virtual ~IHttpClient() = default;
    
    // Contrato canónico avanzado
    virtual HttpResponse execute(const HttpRequest& request) = 0;

    // Métodos de conveniencia retrocompatibles
    virtual HttpResponse get(const std::string& url, uint32_t timeoutMs = 5000);
    virtual HttpResponse post(const std::string& url, const std::string& payload, 
                              const std::string& contentType = "application/json", 
                              uint32_t timeoutMs = 5000);
};

} // namespace http
} // namespace cbdos
```

---

## 4. Diseño de la Interfaz de Usuario (LVGL 9.5)

La interfaz se divide en 3 zonas ergonómicas optimizadas para interacción táctil:

```
┌────────────────────────────────────────────────────────────────────────┐
│ [ < Volver ]              RESTPROBER               [ 💾 Presets ]      │ <- HeaderBar
├────────────────────────────────────────────────────────────────────────┤
│ ┌──────────┐ ┌───────────────────────────────────────────┐ ┌─────────┐ │
│ │ GET    ▼ │ │ http://192.168.1.150:8080/api/relay/0     │ │  SEND 🚀│ │ <- Control Bar
│ └──────────┘ └───────────────────────────────────────────┘ └─────────┘ │
├────────────────────────────────────────────────────────────────────────┤
│ [  HEADERS (2)  ]   [  BODY (JSON)  ]   [★ RESPONSE: 200 OK (38ms) ]   │ <- TabView
│ ┌────────────────────────────────────────────────────────────────────┐ │
│ │ Status: 200 OK          Time: 38 ms          Size: 142 B           │ │
│ │ ────────────────────────────────────────────────────────────────── │ │
│ │ {                                                                  │ │
│ │   "device": "Shelly1",                                             │ │
│ │   "relay": 0,                                                      │ │
│ │   "ison": true,                                                    │ │
│ │   "has_timer": false                                               │ │
│ │ }                                                                  │ │
│ │                                                                    │ │
│ │                                                                    │ │
│ └────────────────────────────────────────────────────────────────────┘ │
├────────────────────────────────────────────────────────────────────────┤
│ [Q] [W] [E] [R] [T] [Y] [U] [I] [O] [P] [  DEL  ]                      │ <- Teclado
│ [A] [S] [D] [F] [G] [H] [J] [K] [L] [   ENTER   ]                      │    LVGL
│ [123] [/] [:] [.] [          ESPACIO          ] [HIDE]                 │  (Auto-toggle)
└────────────────────────────────────────────────────────────────────────┘
```

### Componentes de la Vista:
1. **Barra de Petición Superior:**
   * **Selector de Método:** Dropdown (`lv_dropdown`) con colores estándar:
     * `GET`: Cian `#00F5D4`
     * `POST`: Verde esmeralda `#10B981`
     * `PUT` / `PATCH`: Naranja `#F59E0B`
     * `DELETE`: Rojo coral `#EF4444`
     * `HEAD`: Violeta `#8B5CF6`
   * **Campo de URL:** `lv_textarea` de una sola línea con scroll horizontal y placeholder (`http://...`).
   * **Botón SEND:** Al pulsarse, cambia a estado ocupado (spinner animado o texto `"..."`), desactivando re-envíos simultáneos.
2. **Panel de Pestañas (`lv_tabview`):**
   * **Pestaña 1 - Cabeceras (Headers):** Lista de pares clave-valor (`Content-Type`, `Authorization`, `Accept`, etc.) con botones para agregar o eliminar filas.
   * **Pestaña 2 - Cuerpo (Body):** Área de texto multilinea para ingresar payloads JSON, texto plano o XML. Incluye botones rápidos para formatear o limpiar.
   * **Pestaña 3 - Respuesta (Response):**
     * Cabecera de telemetría: Badge de código HTTP, tiempo RTT y tamaño en bytes.
     * Si `statusCode >= 200 && < 300`: Badge verde.
     * Si `statusCode >= 400`: Badge rojo.
     * Área de texto de sólo lectura con scroll suave para visualizar el cuerpo de la respuesta.
     * Selector secundario para ver el cuerpo crudo o las cabeceras HTTP de respuesta.
   * **Pestaña 4 - Presets e Historial:**
     * Historial de las últimas 10 peticiones ejecutadas para re-ejecución inmediata con 1 toque.
     * Presets preconfigurados para IoT común (Roku Remote, Shelly Relay, Tasmota Info, WLED Effect).
3. **Manejo del Teclado Virtual (`lv_keyboard`):**
   * El teclado se oculta automáticamente cuando se visualiza la respuesta o se navega el scroll, y se despliega con animación fluida al tocar cualquier `lv_textarea`.

---

## 5. Integración con Otras Apps de CBDos

### 5.1. Enlace Cruzado desde LAN Recon (`LanReconView`)
Cuando LAN Recon finaliza su escaneo o el usuario inspecciona una tarjeta de host:
* Si el host tiene abiertos los puertos `80`, `443`, `8080` o `8060`, la tarjeta muestra el botón **`[ Probar REST ]`**.
* Al tocarlo, se invoca:
  ```cpp
  UIManager::getInstance().navigateTo("RestProberView");
  RestProberView::loadTargetUrl("http://" + host.ip + ":" + std::to_string(openPort) + "/");
  ```
* La aplicación se abre inmediatamente con el objetivo configurado, lista para disparar peticiones.

### 5.2. Automatización desde Terminal (Consola CLI)
Comando interactivo en el shell de CBDos:
```bash
curl -X POST http://192.168.1.150/relay/0 -d '{"turn":"toggle"}'
```
Reutiliza el mismo servicio de backend (`RestProberService`), garantizando coherencia en todo el SO.

---

## 6. Consideraciones de Seguridad y Robustez de Memoria

1. **Defensa contra Respuestas Masivas (OOM Protection):**  
   Si una petición devuelve un archivo binario o una página web pesada de 5 MB, el buffer de recepción se trunca estrictamente en `maxBodyCaptureBytes` (por defecto 32 KB), emitiendo una notificación en la interfaz (`"Respuesta truncada a 32 KB"`).
2. **Límite de Tiempo (Watchdog & Timeout):**  
   Timeout configurable por petición (default 8 s). Si el servidor destino no responde, la tarea aborta la conexión TCP sin congelar recursos ni activar el Task Watchdog Timer (TWDT).
3. **Aislamiento de Hilos:**  
   La tarea de red corre con prioridad 3 en Core 0. La comunicación con la UI en Core 1 se realiza mediante callbacks seguros protegidos por mutex o despachados al bucle principal de LVGL (`lv_async_call`).

---

## 7. Plan de Implementación Paso a Paso
 
| Fase | Tarea | Archivos Clave | Estado |
| :---: | :--- | :--- | :---: |
| **Fase 1** | **Contrato Core HTTP y Soporte de Verbos:** Extender `IHttpClient`, `HttpRequest` y `HttpResponse` para soportar `HttpMethod`, cabeceras, buffer capping y métricas RTT. | `core/include/cbdos/http.hpp`<br>`core/src/network/http_client.cpp` | ✅ **Completado** |
| **Fase 2** | **Actualización de HALs en BSPs:** Implementar `execute(HttpRequest)` en `hal_http_p4.cpp` (usando `esp_http_client_set_method`, `esp_http_client_set_header`, `esp_timer`) y en `hal_http_s3.cpp` (usando `HTTPClient::sendRequest`). | `bsp/esp32_p4_jc4880/hal/hal_http_p4.cpp`<br>`bsp/esp32_s3_jc3248/hal/hal_http_s3.cpp` | ✅ **Completado** |
| **Fase 3** | **Servicio Asíncrono `RestProberService`:** Crear el despachador thread-safe en Core 0 con `cbdos::rtos`, validación de `cbdos::network::isConnected()` y gestión de colecciones/presets con `cbdos::storage`. | `core/src/network/RestProberService.hpp`<br>`core/src/network/RestProberService.cpp` | ✅ **Completado** |
| **Fase 4** | **Construcción de Vista UI `RestProberView` (Estilo Hoppscotch):** Interfaz táctil LVGL 9.5 con selector de verbo a color, barra URL, 4 pestañas (Headers, Body, Response, Colecciones) y teclado integrado vía `UIManager::attachKeyboard`. | `core/src/ui/views/RestProberView.hpp`<br>`core/src/ui/views/RestProberView.cpp` | ✅ **Completado** |
| **Fase 5** | **Registro en el Sistema e Integración:** Añadir `RestProber` a `AppRegistry.cpp`, flag `CBDOS_FEATURE_REST_PROBER` en `cbdos_build_profile.h` y botón directo `[ REST 🚀 ]` desde `LanReconView.cpp`. Validación multi-target limpia. | `core/src/ui/AppRegistry.cpp`<br>`core/src/ui/views/LanReconView.cpp`<br>`core/include/cbdos_build_profile.h` | ✅ **Completado** |
| **Fase 6** | **Rediseño Práctico (`DefaultTheme` + 3 pestañas):** Flujo `Pruebas` / `Respuesta` / `Avanzado`, cero `lv_list_*` ni símbolos rotos, Pretty JSON, cabeceras de respuesta, Basic Auth, timeout/TLS Insecure, historial (10), guardado/borrado real con `cJSON` (incluye headers) y variables `{{clave}}` (`{{gateway}}`, `{{iot_ip}}`). | `core/src/network/RestProberService.hpp/.cpp`<br>`core/src/ui/views/RestProberView.hpp/.cpp`<br>`core/src/ui/views/restprober/*` | ✅ **Completado** |
| **Fase 7** | **Importador de Colecciones Externas (Postman v2.1 / OpenAPI 3):** Ver sección 9. Parser JSON con `cJSON` que hidrata colecciones desde microSD/LittleFS o URL y las convierte al formato nativo `/requests`. | `core/src/network/CollectionImporter.hpp/.cpp`<br>`core/src/ui/views/restprober/RestProberView_Modals.cpp` | ✅ **Completado** |

---

## 9. Extensión: Importador de Colecciones Externas (Postman v2.1 / OpenAPI 3)

Respuesta a la necesidad de cargar definiciones de APIs (formatos abiertos
**Postman Collection v2.1** y **OpenAPI/Swagger 3.x**) directamente en el
device desde **microSD** o desde **una URL remota**, sin PC intermedia.

### 9.1. Formatos Soportados

| Formato | Magic Key | Detalle | Estado |
| :--- | :--- | :--- | :---: |
| **Postman Collection v2.x** | `"item": [` + `"request": {` | JSON plano, recursivo con `item[]` anidados (carpetas). Cada petición: `method`, `url` (string u objeto `{raw}`), `header[]`, `body.raw`. | ⬜ Fase 7 |
| **OpenAPI / Swagger** | `"openapi": "3..."` o `"swagger": "2.0"` | Solo versión **JSON** (no YAML). Usa `servers[0].url` como base + cruza `paths` × verbos → requests. Query params desde `parameters[].in=query`. | ⬜ Fase 7 (limitado) |
| YAML (`.yaml` / `.yml`) | — | Rechazado con mensaje: `YAML no soportado; exporta la spec como JSON`. | ✅ Detección |
| HAR / Insomnia v4 | — | Fuera de alcance (Insomnia permite re-exportar como Postman v2.1). | ❌ No planeado |

**Cómo exportar desde el PC:** Postman → `Collections → ⋯ → Export → Collection v2.1`
(o `File → Export`). Insomnia → `Export → Postman`. Hoppscotch → compartir colección en formato JSON. El único paso previo es copiar el `.json` a la microSD o servirla por HTTP.

### 9.2. Pipeline de Importación

```
┌──────────────────────────────────────────────────────────────────────┐
│ FUENTES                                                              │
│  a) MicroSD: /sdcard/rest/collection.json (botón "Cargar Colección") │
│  b) URL:     GET http://.../openapi.json (reusa IHttpClient + HAL)   │
└──────────────────────────┬───────────────────────────────────────────┘
                           ▼
  ┌────────────────────────────────────────────────────────────────┐
  │ CollectionImporter (core/src/network/CollectionImporter.hpp)   │
  │  1. Sniff de formato (openapi/swagger vs. item/request)        │
  │  2. Parser JSON streaming de UNA pasada (límite de buffer)     │
  │  3. Conversión a http::HttpRequest[]                           │
  │  4. Persistencia reusando RestProberService::saveRequest()     │
  │     en /requests, con prefijo = nombre de la colección         │
  └──────────────────────────┬─────────────────────────────────────┘
                             ▼
  ┌────────────────────────────────────────────────────────────────┐
  │ Hidratación UI: rebuildCollectionsList() funciona sin cambios;│
  │ cada endpoint queda como fila [METHOD] nombre en Colecciones. │
  └────────────────────────────────────────────────────────────────┘
```

### 9.3. Reglas de Mapeo Postman v2.1 → HttpRequest

```json
{ "info": { "name": "Mi API" },
  "item": [
    { "name": "Carpeta", "item": [ { "name": "Endpoint X",
      "request": { "method": "POST",
                   "url": "http://..."  ó { "raw": "http://..." },
                   "header": [ { "key": "Content-Type", "value": "application/json" } ],
                   "body": { "raw": "{ ... }" } } } ] } ] }
```

* `item[]` se recorre recursivamente; el nombre de la carpeta se antepone al nombre del request (`"Carpeta/Endpoint X"`), profundidad máxima 3.
* `request.url` puede ser string u objeto; se prefiere `url.raw` si existe.
* `request.header[]` → `req.headers` (máximo 16 cabeceras).
* `request.body.raw` → `req.body`; `mode: urlencoded` se reconstruye como `a=b&c=d` y se sugiere en headers `x-www-form-urlencoded`.
* Variables `{{var}}` de Postman **no se resuelven**: quedan literales y un toast informa `N variables sin resolver`.
* Se ignoran: `scripts`, `tests`, `events`, `response` examples.

### 9.4. Reglas de Mapeo OpenAPI 3 → HttpRequest

* Base: `servers[0].url`; si no existe, `http://localhost`.
* Cada combinación `(path, method)` con `method ∈ {get, post, put, delete, patch, head}` genera un `HttpRequest`.
* Nombre del request: primero `summary`, luego `operationId`, luego fallback `"METHOD /path"`.
* Parámetros `in: query` se concatenan a la URL (`?a=&b=`) como placeholders editables.
* Parámetros `in: path` se dejan literales `{param}` dentro de la URL para completar en UI.
* `requestBody.schema` → se coloca un JSON placeholder `{}` con header `Content-Type: application/json`; el toast avisa si el body es `required: true`.
* **No** se resuelven `components.schemas`, `$ref`, `allOf` ni `oneOf` (refinamiento opcional futuro).

### 9.5. Límites de Memoria (MCU)

| Concepto | Valor | Origen |
| :--- | :---: | :--- |
| Tamaño máx. de archivo de colección | 256 KB | Estricto; evita OOM en heap fragmentado |
| Máx. peticiones por importación | 128 | Cuota de FS, garantiza lista navegable con scroll fluido |
| Máx. headers por request | 16 | Coherente con `RestProberView_Headers` |
| Máx. URL | 512 B | Coherente con `HttpRequest::url` |
| Máx. body capturado por request guardado | 8 KB | Previene saturar LittleFS/SD con 100 bodies grandes |
| Descarga de la spec por URL | `maxBodyCaptureBytes = 256 KB` | Respeta el buffer capping existente |

### 9.6. Interfaz de Usuario (Pestaña Colecciones)

```
┌────────────────────────────────────────┐
│ ── IMPORTAR ────────────────────────── │
│ [📥 Desde MicroSD]  [🌐 Desde URL]     │   ← 2 botones nuevos
│ ┌─────────────────────────────────────┐│
│ │ 🗂 PLANTILLAS IOT (PRESETS)         ││
│ │ ... (lista existente)               ││
│ │ 🗂 PETICIONES GUARDADAS (/requests) ││
│ │ ... (lista existente)               ││
│ └─────────────────────────────────────┘│
└────────────────────────────────────────┘
```

* **[📥 Desde MicroSD]:** Modal que lista el directorio `/sdcard/rest` (así como inspecciona también `/littlefs/rest` como fallback, coherente con `getStorageDirectory()`), acepta `.json`.
* **[🌐 Desde URL]:** Modal con `lv_textarea` para URL absoluta; la descarga usa `RestProberService::sendRequestAsync` existente con el mismo buffer cap, y el parse corre en el mismo hilo asíncrono de Core 0. Badge de progreso "Descargando...".
* **Feedback:** Toast de éxito `Importados N endpoints de "<collection>"` o errores descriptivos (`JSON invalido`, `Formato no reconocido`, `Demasiados endpoints`, `Límite 256 KB`).

### 9.7. CLI (extensión de la sección 5.2)

```bash
restimport postman /sd/rest/prod.json            # importa archivo local
restimport openapi http://10.0.0.5/openapi.json  # importa por URL
restimport info                                  # muestra formato detectado sin importar
```

**Borrador de contrato Core:**

```cpp
namespace cbdos::network {

enum class CollectionFormat { Unknown, PostmanV2, OpenApi3 };

struct CollectionImportResult {
    bool ok = false;
    CollectionFormat format = CollectionFormat::Unknown;
    int imported = 0;
    int skipped = 0;
    int unresolvedVars = 0;
    std::string errorMessage;
};

class CollectionImporter {
public:
    // Detecta formato sin importar
    static CollectionFormat sniffFormat(const std::string& content);
    // Importa desde contenido ya leído (SD o URL)
    static CollectionImportResult import(const std::string& content,
                                         const std::string& collectionName);
};

} // namespace cbdos::network
```

La implementación **no duplica persistencia**: reutiliza `RestProberService::saveRequest()`.
La pestaña Colecciones solo agrega los dos botones y delega el 100% del trabajo en
`CollectionImporter`, manteniendo la pureza de capas (UI → Service → Storage/HTTP HAL).

---

## 8. Estructura Modular de Presentación (`core/src/ui/views/restprober/`)

Para evitar ediciones destructivas y mantener archivos concisos y mantenibles (< 180 líneas c/u):

* **[`RestProberView.hpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/views/RestProberView.hpp) & [`RestProberView.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/views/RestProberView.cpp) (~170 líneas):** Orquestador del ciclo de vida (`onCreate`, `onDestroy`, `onShow`, `onHide`), integración con `HeaderBar`, creación del `lv_tabview` y despacho asíncrono hacia `RestProberService`.
* **[`RestProberCommon.hpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/views/restprober/RestProberCommon.hpp) (~35 líneas):** Paleta de colores y resolución cromática según el método HTTP.
* **[`RestProberView_ControlBar.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/views/restprober/RestProberView_ControlBar.cpp) (~80 líneas):** Selector desplegable de verbos HTTP con color reactivo, barra de URL y botón de envío (SEND 🚀).
* **[`RestProberView_Headers.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/views/restprober/RestProberView_Headers.cpp) (~145 líneas):** Pestaña de cabeceras HTTP, creación dinámica de pares clave-valor y eliminación reactiva.
* **[`RestProberView_Body.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/views/restprober/RestProberView_Body.cpp) (~70 líneas):** Editor multilínea del cuerpo de la petición con accesos rápidos a plantillas JSON y limpieza.
* **[`RestProberView_Response.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/views/restprober/RestProberView_Response.cpp) (~120 líneas):** Pestaña de respuesta con badge de estado HTTP coloreado, métricas RTT/tamaño y visor de payload solo-lectura.
* **[`RestProberView_Collections.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/views/restprober/RestProberView_Collections.cpp):** Pestaña `Pruebas` con tarjetas flex (`DefaultTheme`), barra de acciones rápidas (`SD`, `URL`, `{{}} Vars`), pruebas rápidas con botón de ejecución directa, historial reciente y guardadas/importadas con borrado.
* **[`RestProberView_Modals.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/views/restprober/RestProberView_Modals.cpp):** Modales táctiles para guardar con nombre personalizado, gestionar variables de entorno `{{clave}}` e importar colecciones OpenAPI 3 / Postman v2.1 desde SD/LittleFS o URL.


