# Restricción de Puerto USB Único y Flasheo en JC3248W535 (ESP32-S3)

**Documento:** `specs/hardware/jc3248_usb_unico_y_flasheo.md`  
**Plataforma:** JC3248W535 (`bsp/esp32_s3_jc3248`, ESP32-S3)  
**Estado:** Vigente (Regla de Hardware)

## 1. Causa Física: Un Solo Puerto USB

La placa **JC3248W535** dispone de **un único puerto físico USB-C** conectado directamente al controlador USB-OTG nativo del ESP32-S3 (no tiene un puente UART-USB secundario independiente).

Ese único puerto se comparte entre:
- Los **4 modos USB puros** de CBDos (`UsbMode::Hid`, `UsbMode::Fido`, `UsbMode::Cdc`, `UsbMode::Host`).
- El **ROM Bootloader** para flasheo de firmware.

## 2. Por Qué Falla el Flasheo si la Placa No Está en Modo Correcto

- Como el único puerto físico cambia de rol según el modo activo en NVS, cuando el ESP32-S3 no expone el puerto adecuado hacia el PC host, PlatformIO/`esptool` no puede conectar.
- **Para poder flashearla, la JC3248 necesita ponerse en modo HID/Bootloader desde la propia placa** para exponer el puerto hacia el host.
- **No es un error de configuración de PlatformIO.**

## 3. Configuración Congelada en `bsp/esp32_s3_jc3248/platformio.ini`

Los siguientes parámetros son **intencionales y fijos por arquitectura** (ver `specs/architecture/plan_4_modos_usb_puros_con_cdc.md`) y **están estrictamente prohibidos de modificar** al depurar problemas de flasheo:

```ini
board_upload.before_reset = no-reset
upload_flags =
    --after=watchdog-reset

build_flags =
    ...
    -DARDUINO_USB_CDC_ON_BOOT=0
    -DARDUINO_USB_MODE=0
```

| Flag | Motivo |
|---|---|
| `board_upload.before_reset = no-reset` | Evita forzar un reset USB incompatible con el modo actual en el único puerto OTG. |
| `--after=watchdog-reset` | Reinicia la placa limpiamente por watchdog al terminar la escritura en flash. |
| `-DARDUINO_USB_CDC_ON_BOOT=0` | Impide que Arduino inyecte un descriptor CDC al arranque y colisione con modos puros (HID/FIDO2). |
| `-DARDUINO_USB_MODE=0` | Mantiene el controlador USB-OTG bajo control de TinyUSB. |

## 4. Procedimiento Oficial de Flasheo

1. Asegurarse de que la JC3248 esté en **modo HID/Bootloader** (expuesta al host).
2. Ejecutar exclusivamente PlatformIO:
   ```bash
   pio run -d bsp/esp32_s3_jc3248 [-e <env>] -t upload
   ```
3. **Prohibiciones:**
   - **NO** modificar `bsp/esp32_s3_jc3248/platformio.ini` ni sus modos/flags USB.
   - **NO** pedir al usuario pulsar botones físicos (`BOOT`/`RST`).
   - **NO** invocar `esptool` manualmente ni enviar `CBDOS:BOOTLOADER` por CLI antes de flashear (bloquea el endpoint nativo con `[Errno 71] Protocol error` en Linux).
   - Si el puerto no aparece, **detenerse e informar al usuario** sin alterar ningún archivo de configuración.
