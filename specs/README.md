# Especificaciones Técnicas e Ingeniería de CBDos

Documentación técnica viva de **CBDos (CyBerDeck OS)**: contratos de servicios, referencia de APIs, arquitectura del núcleo, hardware y protocolos.

> Portal web de usuario: [kaber420.github.io/cbdos](https://kaber420.github.io/cbdos/) (alojado en [`../docs/`](../docs/)).

---

## Estructura de `specs/`

```
specs/
├── api/           -> Contrato de servicios del SO, referencia de APIs C++ y Lua++
├── architecture/  -> Arquitectura del Core, HAL, seguridad, USB, shells y vistas
├── hardware/      -> Pinouts GPIO, conectores, alimentación y flasheo de campo
├── storage/       -> Almacenamiento SPIFFS, MicroSD, NVS y MsgPack
├── network/       -> Protocolos RF/Mesh, coprocesadores y conectividad
└── host-pc/       -> Configuración de host Linux (udev, ModemManager)
```

---

## 1. SDK, Servicios del Sistema y APIs (`specs/api/`)

- **[Contrato de Servicios del Sistema](api/system_services_contract.md):** **Lectura obligatoria.** Mapa de servicios centrales (`NotificationCenter`, `PermissionManager`, `SystemModalCoordinator`, `LockService`, `CameraBroker`, `AppRegistry`) y regla de consumo sin duplicación en apps.
- **[Referencia de APIs del Core (SDK)](api/core_apis_reference.md):** Documentación de `cbdos::system`, `storage`, `audio`, `uart`, `flasher`, `display`, `network`, `theme`, `lua`, `hid`, `ducky`, `notifications`, `permissions`, `SystemModalCoordinator`, `security` y `camera`.
- **[Guía para Crear una App Nativa](api/how_to_create_an_app.md):** Tutorial para vistas en LVGL 9.5 dentro de `apps/main/`.
- **[Especificación de Lua++ y `.luapp`](api/luapp_specification.md):** Formato de micro-aplicaciones dinámicas y bindings disponibles.

---

## 2. Arquitectura y HAL (`specs/architecture/`)

- **[Arquitectura Agnóstica y HAL](architecture/hal_and_core_architecture.md):** Desacoplamiento `core/` vs `bsp/` y contratos HAL.
- **[Notificaciones, Modales y Foco LVGL](architecture/especificacion_notificaciones_modales_y_foco_lvgl.md):** Diseño del sistema global de toasts, `NotificationCenter` y `SystemModalCoordinator`.
- **[Unificación de Servicios Core y Shell](architecture/especificacion_unificacion_servicios_core_y_desacoplamiento_shell.md):** Separación entre servicios del sistema, shell y apps.
- **[Shell Modular y App Drawer](architecture/especificacion_shell_modular_y_app_drawer.md):** Layout del escritorio, `HeaderBar` y lanzador de apps.
- **[AppRegistry e Iconografía Dinámica](architecture/especificacion_app_registry_e_iconografia_dinamica.md):** Registro automático (`gen_apps`), i18n e iconos por app.
- **[Modos de Vista y HeaderBar](architecture/especificacion_modos_vista_adaptativos_y_redisenio_headerbar.md):** `ViewMode` (`Translucent`, `Solid`, `Immersive`) y barra superior.
- **[Ecosistema Lua Apps](architecture/lua_app_ecosystem_and_runtime_architecture.md):** Runtime aislado en PSRAM y APIs Lua.
- **[Gestor USB, Modos y BadUSB](architecture/especificacion_tecnica_gestor_usb_modos_y_api_badusb.md):** Modos USB compuestos y automatización HID.
- **[USB Host CDC-ACM y Periféricos](architecture/especificacion_usb_device_manager_y_ecosistema_perifericos.md):** Gestión de dispositivos USB conectados.
- **[Mochilas Modulares & NFC](architecture/backpack_manager_and_dynamic_gpio_nfc_spec.md):** Auto-detección en conector JP1.
- **[Seguridad y Cifrado](architecture/security_and_encryption_specification.md):** Cifrado y autenticación de nodos.

---

## 3. Hardware (`specs/hardware/`)

- **[Mapa Completo de Pines y Puertos](hardware/pinouts_and_ports.md):** GPIOs, buses I2C/I2S/SPI, JP1 y UART.
- **[Resumen de Hardware](hardware/hardware_summary.md):** Flash, PSRAM y periféricos soportados por placa.
- **[USB Único y Flasheo en JC3248](hardware/jc3248_usb_unico_y_flasheo.md):** Restricción física de puerto único y flujo de flasheo PlatformIO.
- **[Programador de Campo USB-C](hardware/usb_c_field_flasher_milestone.md):** Flasheo autónomo de ESP32-C3/C6 desde ESP32-P4.
- **[Medición de Batería (IP5306 + ADC)](hardware/battery_ip5306_measurement_and_headerbar_spec.md):** Divisor resistivo e indicador en `HeaderBar`.

---

## 4. Almacenamiento (`specs/storage/`) y Red (`specs/network/`)

- **Almacenamiento:** [`spiffs_and_msgpack_spec.md`](storage/spiffs_and_msgpack_spec.md), [`nvs_persistencia_fastboot.md`](storage/nvs_persistencia_fastboot.md), [`playlists_and_portable_storage.md`](storage/playlists_and_portable_storage.md).
- **Red y Mesh:** [`esp32_p4_c6_hosted_wifi.md`](network/esp32_p4_c6_hosted_wifi.md), [`especificacion_direccionamiento_ipv4_mesh_y_pseudo_arp.md`](network/especificacion_direccionamiento_ipv4_mesh_y_pseudo_arp.md), [`modelo_capas_red_interfaces_fisicas_y_enrutamiento.md`](network/modelo_capas_red_interfaces_fisicas_y_enrutamiento.md).
