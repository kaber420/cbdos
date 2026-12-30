# Plan de Arquitectura: Subsistema de Camara Zero-Trust, Permisos y Privacidad (CBDos)

**Documento:** `specs/architecture/plan_subsistema_camara_permisos_y_privacidad.md`  
**Estado:** Plan / Especificacion (sin implementar aun en C++)  
**Objetivo:** Definir un subsistema de camara seguro, auditable y desacoplado para CBDos (empezando por **JC1060P470C / ESP32-P4 v3+**) con broker central de acceso, permisos explicitos, indicador ineludible en uso, kill-switch global y modo aislado de escaneo QR.

---

## 1. Principios Rectores (Zero-Trust & Offline-First)

1. **Cero acceso directo al hardware:** Ninguna app nativa, servicio ni script Lua puede abrir `esp_cam_ctlr_csi`, tocar el bus I2C/SCCB del sensor ni leer framebuffers por su cuenta. Toda interaccion pasa obligatoriamente por `cbdos::camera::CameraBroker`.
2. **Arranque 100% apagado:** Al iniciar el SO, la camara permanece energizada en reposo (cero DMA CSI, cero tareas de captura, cero reservas de PSRAM). Los buffers solo se asignan tras una aprobacion valida y se limpian (`memset(0)`) y liberan inmediatamente al cerrar la sesion.
3. **Honestidad de hardware via CDT:** La presencia de camara se declara en `boards/*.json` (generado a `cbdos_device_tree.h`) y se confirma por sonda real I2C (`CHIP_ID` del sensor):
   - **`jc1060p470.json` (ESP32-P4 v3+):** declara `"camera"` (`mipi_csi`, 2 lanes, `i2c_port: 1`, `sda: 7`, `scl: 8`, soporte para `SC2336` / `OV5647`).
   - **`jc4880p443.json` (ESP32-P4 rev 1.3 test):** sin modulo instalado -> `isHardwarePresent() == false` (la UI no muestra botones muertos de camara).
   - **`jc3248w535.json` (ESP32-S3):** sin camara -> `isHardwarePresent() == false`.

---

## 2. Arquitectura: `CameraBroker` + `CameraSessionLease`

```text
  App Nativa (Kerberos / Galeria)      Script Lua / App Externa
               |                                  |
               |   requestAccess(CameraRequest)   |
               +----------------+-----------------+
                                |
                                v
                 +------------------------------+
                 |   cbdos::camera::CameraBroker|  <-- Politica NVS ("cbdos_cam")
                 |  - Exclusivo (1 sesion max)  |  <-- Kill-Switch global
                 |  - Watchdog timeoutMs        |  <-- Auto-revocacion por UI/Lock
                 +--------------+---------------+
                                |
        +-----------------------+-----------------------+
        | (si requiere permiso)                         | (si aprobado)
        v                                               v
 CameraPermissionModal                      CameraSessionLease (RAII)
  (lv_layer_top())                           - Indicador "CAM" ineludible
  Denegar / 1 vez / Siempre*                 - 1-Tap Emergency Cut
                                             - QrScanOnly: quirc -> solo texto
                                             - Preview / Photo: HAL CSI P4
```

### 2.1. Contrato de Solicitud (`CameraRequest`)
- `appId`: identificador unico de la app (ej. `"kerberos"`, `"lua:<nombre>"`).
- `appName`: nombre legible mostrado al usuario.
- `origin`: `SYSTEM_NATIVE` vs `LUA_SCRIPT` / externo.
- `purpose`: motivo explicito en texto plano (ej. `"Escanear codigo QR 2FA"`).
- `accessMode`:
  - **`QrScanOnly` (minimo privilegio):** el SO abre su propio visor seguro (`CameraQrScannerModal`), decodifica el frame internamente con `quirc` y devuelve **unicamente el string del QR** (ej. `otpauth://...`). El solicitante jamas recibe pixeles crudos de la camara.
  - **`PreviewStream`:** vista previa en vivo para apps autorizadas.
  - **`StillPhoto`:** captura puntual de una imagen.
- `timeoutMs`: watchdog obligatorio (default `30000` ms para `QrScanOnly`). Al vencer, la sesion se corta sola.

### 2.2. Exclusividad y `CameraSessionLease` (RAII)
- Solo puede existir **una sesion activa** a la vez; cualquier segunda solicitud mientras haya sesion activa se rechaza con estado `Busy`.
- Al destruirse o revocarse el `CameraSessionLease`, se ejecuta el apagado fisico del stream CSI/sensor, `memset(0)` del framebuffer y liberacion de PSRAM.

---

## 3. Sistema de Permisos y Kill-Switch (`cbdos_cam` en NVS)

### 3.1. Politicas Globales (configurables en `SecurityConfigView` / `QuickSettingsPanel`)
1. **`AskEveryTime` *(por defecto)*:** muestra siempre el modal de aprobacion antes de encender la camara.
2. **`PerApp`:** permite guardar reglas persistentes `Allow` / `Ask` / `Deny` por `appId` **unicamente para apps nativas**. Los scripts Lua y origenes externos **siempre** piden aprobacion por sesion.
3. **`Blocked` (Kill-Switch global):** bloquea el acceso a la camara en todo el sistema operativo de forma inmediata y rechaza cualquier solicitud sin tocar el hardware.

### 3.2. `CameraPermissionModal` (en `lv_layer_top()`)
Antes de energizar el sensor, se despliega un modal con:
- Nombre y origen de la app (`[Nativa]` vs `[Script Lua]`).
- Motivo exacto (`purpose`).
- Alcance / modo (`Solo lectura QR` vs `Acceso a imagen`).
- Acciones:
  - **`Denegar`** (cierra y devuelve `Denied`).
  - **`Permitir 1 vez`** (concede un lease temporal unico).
  - **`Permitir siempre`** *(visible solo para apps nativas cuando la politica global es `PerApp`)*.

---

## 4. Indicador Ineludible de Uso y Corte de Emergencia

1. **Controlado por `CameraBroker`, no por la app:** en cuanto el stream CSI se enciende, el broker activa el indicador visual de forma obligatoria:
   - Insignia activa **`CAM`** en `HeaderBar` (rojo/naranja de alta visibilidad).
   - Si la vista actual oculta `HeaderBar` (pantalla completa), se muestra una pildora flotante minima en `lv_layer_top()` indicando `<appName> usando camara`.
2. **Corte de emergencia en 1 toque (1-Tap Emergency Cut):** tocar la insignia/pildora **`CAM`** revoca de inmediato el lease activo, apaga el sensor CSI y borra los buffers.
3. **Auto-revocacion automatica:** el broker cancela la sesion activa automaticamente ante cualquiera de estos eventos:
   - Cambio o cierre de vista (`UIManager::pushView` / `popView` / `returnToRootView`).
   - Bloqueo de pantalla (`LockService::lock()`).
   - Suspension o gestion de energia (`PowerManager`).
   - Vencimiento de `timeoutMs`.

---

## 5. Fases de Implementacion

| Fase | Alcance | Archivos principales |
| :--- | :--- | :--- |
| **Fase 1** | Esquema CDT + Core `CameraBroker`, permisos NVS (`cbdos_cam`) y RAII lease | `tools/cdtc.py`, `boards/jc1060p470.json`, `core/include/cbdos/camera.hpp`, `core/src/system/camera_broker.cpp` |
| **Fase 2** | UI de privacidad: modal de permisos, indicador ineludible con corte en 1 toque, Kill-Switch y tabla de permisos por app | `core/src/ui/modals/CameraPermissionModal.*`, `core/src/ui/components/HeaderBar.*`, `core/src/ui/UIManager.cpp`, `core/src/ui/views/SecurityConfigView.cpp` |
| **Fase 3** | Driver HAL MIPI-CSI + ISP en P4 v3+ con deteccion real por I2C (`CHIP_ID`) | `bsp/esp32_p4_v3/hal/hal_camera_p4.cpp` |
| **Fase 4** | Decodificador QR `quirc` en `core/` + visor aislado `CameraQrScannerModal` conectado a `KerberosView` (`2FA TOTP`) y binding Lua seguro (`camera.scan_qr(motivo)`) | `core/src/camera/quirc/*`, `core/src/ui/modals/CameraQrScannerModal.*`, `core/src/apps/kerberos/KerberosView.cpp`, `core/src/lua/bindings/*` |

> **Nota para placas sin camara (JC4880 / S3):** en paralelo se puede soportar importacion de codigos 2FA TOTP por **CLI serie** (`totp add "otpauth://..."`) o decodificando una imagen QR desde **MicroSD** con el mismo motor `quirc`.
