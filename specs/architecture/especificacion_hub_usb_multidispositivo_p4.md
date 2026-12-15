# Especificación Técnica: Hub USB 2.0 Multi-Dispositivo en ESP32-P4 (CBDos)

> **Estado:** Aprobado para implementación (`bsp/esp32_p4_v3` y `core/`).  
> **Target principal:** ESP32-P4 v3+ (Guition JC1060P470C, controlador DWC2 High-Speed 480 Mbps + PHY UTMI).  
> **Retrocompatibilidad:** 100% compatible con `bsp/esp32_p4_jc4880` (`<v3`) y `bsp/esp32_s3_jc3248`.

---

## 1. Propósito y Alcance

Permitir la conexión simultánea de múltiples periféricos USB a través de un **Hub USB 2.0** conectado al puerto USB-C OTG High-Speed del ESP32-P4, incluyendo múltiples coprocesadores ESP32 (`0x303A:0x1001`) que comparten idéntico VID/PID, teclados HID y puentes USB-UART (CP210x, CH340, FTDI), manteniendo compatibilidad total con Terminal Serial, Flasher (`usb_cdc_loader_port`) y clientes SDR.

---

## 2. Configuración del Kernel USB Host (ESP-IDF v5.5.5)

En `bsp/esp32_p4_v3/sdkconfig.defaults`:

```ini
# USB Host Hub Support (Multi-Device)
CONFIG_USB_HOST_HUBS_SUPPORTED=y
CONFIG_USB_HOST_HUB_MULTI_LEVEL=y
CONFIG_USB_HOST_CONTROL_TRANSFER_MAX_SIZE=1024
```

- `CONFIG_USB_HOST_HUBS_SUPPORTED=y`: habilita el driver interno `hub` y `ext_port` en el componente `usb` de ESP-IDF.
- `CONFIG_USB_HOST_HUB_MULTI_LEVEL=y`: permite hubs en cascada.
- `CONFIG_USB_HOST_CONTROL_TRANSFER_MAX_SIZE=1024`: asegura margen suficiente para descriptores largos de hubs y dispositivos compuestos.

---

## 3. Filtrado de Hubs e Identificación Unívoca

### 3.1. Filtrado de Clase Hub (`0x09`)
En `on_native_new_dev_cb(usb_device_handle_t usb_dev)`:
- Si `desc->bDeviceClass == 0x09` (USB Hub), el driver de hubs de ESP-IDF gestiona la enumeración de puertos downstream internamente. El HAL registra el evento en log y **no** lo añade como dispositivo final en la tabla de clientes.

### 3.2. Triangulación por `dev_addr`, `hubPort` y `serialNumber`
Para distinguir múltiples módulos ESP32 con el mismo `VID:PID`, en `on_native_new_dev_cb` se invoca `usb_host_device_info(usb_dev, &dev_info)` extrayendo:
- `devAddr = dev_info.dev_addr` (dirección única `1..127` asignada por el bus USB).
- `hubPort = dev_info.parent.port_num` (puerto físico del hub padre; `0` si está directo en el root port).
- `serialNumber`: conversión ASCII segura del descriptor UTF-16LE `dev_info.str_desc_serial_num` (MAC de fábrica en módulos Espressif).
- `manufacturer` y `product`: conversión ASCII de `str_desc_manufacturer` / `str_desc_product` con fallback a tabla de VID/PID conocidos cuando falten descriptores.

---

## 4. Evolución Retrocompatible de `core/include/cbdos/usb_host.hpp`

### 4.1. `UsbDeviceInfo`
Se añaden dos campos con valores por defecto seguros:
- `uint8_t devAddr = 0;`
- `uint8_t hubPort = 0;`

### 4.2. `IUsbHostBackend`
Se mantienen intactos `isDeviceConnected()`, `getActiveDevice(UsbDeviceInfo&)` y `getCdcChannel()`, y se añaden métodos virtuales con implementación por defecto para no romper backends de un solo dispositivo (`S3UsbHostBackend` o `JC4880`):
- `virtual size_t getConnectedDevices(std::vector<UsbDeviceInfo>& outDevices) const`
- `virtual IUsbCdcChannel* getCdcChannel(uint8_t devAddr)`
- `virtual bool setDefaultDevice(uint8_t devAddr)`
- `virtual uint8_t getDefaultDeviceAddr() const`

---

## 5. Pool Fijo de Canales CDC y Cuarentena por Dispositivo

### 5.1. `P4UsbHostBackend` (`MAX_USB_DEVICES = 8`)
Reemplaza `m_activeDevice` y `m_activeDriver` únicos por un arreglo fijo de `MAX_USB_DEVICES = 8` `DeviceSlot`:
- `UsbDeviceInfo info`
- `P4UsbCdcChannel cdcChannel`
- `IUsbDriver* activeDriver`
- `int64_t quarantineUntilUs` (cuarentena independiente por `devAddr` para que el reset DTR/RTS de un target no afecte a otros dispositivos del hub)
- `bool inUse`

`m_defaultDevAddr` apunta al dispositivo seleccionado por defecto para consumidores legados (`getActiveDevice()`, `getCdcChannel()`, Flasher y Terminal). Si el dispositivo por defecto se desconecta, se reasigna automáticamente al primer slot CDC conectado disponible (o `0` si no queda ninguno).

### 5.2. `P4UsbCdcChannel` Multi-Instancia
- Almacena `m_devAddr` asociado al slot.
- **Asignación lazy de buffers:** `m_flasherStreamBuf` (16 KB) y `m_terminalRingBuf` (16 KB) se crean en `ensureBuffers()` dentro de `onAttach()`, evitando consumir 32 KB por cada slot vacío del pool.
- **Apertura direccionada:** Para dispositivos CDC-ACM / Espressif USB-Serial-JTAG (`0x303A`) y genéricos, utiliza `cdc_acm_host_open_v2(&open_cfg, &m_cdcDev)` especificando `open_cfg.dev_addr = dev.devAddr`. Para puentes CP210x (`0x10C4`) y CH34x (`0x1A86`) mantiene `cp210x_vcp_open` / `ch34x_vcp_open`.
- En `CDC_ACM_HOST_DEVICE_DISCONNECTED`, `cdcDevEventCallback` cierra `m_cdcDev` y envía al backend el evento de desconexión con el `m_devAddr` exacto del canal.

---

## 6. Comandos CLI de Consola (`hal_console_p4.cpp`)

El comando `usb` en la consola del sistema soporta:
- `usb` / `usb list`: lista todos los dispositivos conectados con `[addr=N, port=P]`, `VID:PID`, `Serial`, `Fabricante/Producto`, `Clase` y marca `[DEFAULT]` en el activo.
- `usb select <addr>`: cambia el dispositivo CDC por defecto (`backend->setDefaultDevice(addr)`) para Terminal y Flasher.
