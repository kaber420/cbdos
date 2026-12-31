# `cam_ov02c10` — Driver local OV02C10 para CBDos (ESP32-P4)

## Atribución y Licencia

- **Autor y licencia original:** Espressif Systems (Shanghai) CO LTD — **Apache-2.0** (cabeceras `SPDX-FileCopyrightText` y `SPDX-License-Identifier: Apache-2.0` preservadas en todos los archivos fuente).
- **Procedencia de referencia:** tomado de `references/ESP32_P4_Launcher/drivers/espressif__esp_cam_sensor/sensors/ov02c10` (`esp_cam_sensor` v1.2.1).
- **Motivo:** la versión estable actual de `espressif/esp_cam_sensor` (**2.7.0**) en el ESP Component Registry no incluye el sensor **OV02C10** (`CHIP_ID = 0x5602`, SCCB `0x36`), que es el sensor físico montado en la placa **Guition JC1060P470C**.

## Integración

Este componente se registra automáticamente en `esp_cam_sensor` / `esp_video` mediante la macro oficial `ESP_CAM_SENSOR_DETECT_FN` cuando están activos:

- `CONFIG_CAMERA_OV02C10=y`
- `CONFIG_CAMERA_OV02C10_AUTO_DETECT_MIPI_INTERFACE_SENSOR=y`
- `CONFIG_CAMERA_SENSOR_MOTOR_DETECT_METHOD_DYNAMIC_LINK=y`

El archivo `cfg/ov02c10_default.json` se conserva para referencia de tuning IPA.
