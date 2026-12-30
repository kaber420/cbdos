# Ideas Seleccionadas de ESP32_P4_Launcher: USB Hubs y MSCD

**Fecha:** 30 de diciembre de 2026  
**Estado:** Backlog de Ideas (solo revisión, sin implementación)  
**Origen:** [ESP32_P4_Launcher `v0.54.0` (`074f4ed`)](file:///home/kaber420/Documentos/proyectos/cbdos/references/ESP32_P4_Launcher)

### Relacionado en CBDos
- [especificacion_hub_usb_multidispositivo_p4.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/architecture/especificacion_hub_usb_multidispositivo_p4.md)
- [proposal_virtual_usb_drive_and_video_player.md](file:///home/kaber420/Documentos/proyectos/cbdos/specs/proposals/proposal_virtual_usb_drive_and_video_player.md)

---

## 1. USB Hubs en ESP32-P4 (Prioridad Alta)

Referencias directas:
- [hcd_dwc.c](file:///home/kaber420/Documentos/proyectos/cbdos/references/ESP32_P4_Launcher/components/usb/hcd_dwc.c) (commits `ae64b4e`, `b39587a`)
- [lx_input_usb.c](file:///home/kaber420/Documentos/proyectos/cbdos/references/ESP32_P4_Launcher/components/lx_input/lx_input_usb.c) (commits `b8231cc`, `2a569ed`, `657fb26`)

### Ideas aprovechables
1. **Préstamo dinámico de canales hardware DWC2**:
   - Solo los pipes **Control** y **Bulk** piden prestado un canal mientras tienen URBs en cola y lo liberan al terminar.
   - Los pipes **Interrupt** e **Isochronous** (teclado, ratón, hubs) mantienen su canal fijo para no reescribir la *frame list* ni perder reportes.
   - **Utilidad en CBDos**: conectar simultáneamente por un solo puerto USB del P4 teclado físico + adaptador USB-Serial/MeshCore + pendrive USB sin agotar canales DWC2.
2. **Fallback automático High-Speed → Full-Speed con hold de 3 s**:
   - Con `USB_HOST_ENABLE_ENUM_FILTER_CALLBACK`, detectar un hub HS incompatible, rechazarlo, reiniciar el puerto en Full-Speed y sostener FS durante **3 segundos** para evitar el bucle de re-enumeración en hubs integrados o económicos.
3. **Almacenamiento USB en campo**:
   - Lectura/copia de configs, scripts, firmwares o capturas desde un pendrive sin tocar la microSD interna.

---

## 2. MSCD — USB Mass Storage Device

Referencias directas:
- [lx_msc.h](file:///home/kaber420/Documentos/proyectos/cbdos/references/ESP32_P4_Launcher/components/lx_usbd/lx_msc.h)
- [lx_msc.c](file:///home/kaber420/Documentos/proyectos/cbdos/references/ESP32_P4_Launcher/components/lx_usbd/lx_msc.c) (commit `0d5f867`)

### A. Modo SD como USB seguro
- **Expulsión real vs spin-down**: interpretar solo `START STOP UNIT` con el bit `eject` como expulsión, evitando reinicios falsos cuando el PC suspende el puerto.
- **Protección contra corrupción FAT32**: flags `dirty`, `generation` y log de eventos del host (`lx_msc_activity`, `lx_msc_host_event`) para impedir volver al SO mientras el PC sigue escribiendo.
- **Utilidad en CBDos**: transferir apps Lua, assets, audio o extraer logs/capturas sin sacar físicamente la microSD.

### B. Modo Disco RAM volátil en PSRAM (`lx_msc_prepare_ram`)
- **CBDos conserva el control de su microSD** mientras expone un pequeño volumen (ej. 4–16 MB) en PSRAM al PC.
- **Buzón de intercambio efímero sin red**: exportar reportes, capturas o logs al volumen RAM; al desconectar/apagar desaparece sin rastro en flash/SD.
- **Entrega segura desde Vault**: exponer archivos descifrados en PSRAM (incluso con `read_only = true`) sin escribirlos jamás en claro en la microSD.
- **Kit de rescate en campo**: volumen `read_only` con scripts/utilidades/configs para cualquier equipo sin internet.

---

## 3. Descartado Explícitamente
- **Bluetooth Classic / A2DP / Gamepads vía dongle USB externo**: innecesario en un cyberdeck portátil; con el **ESP32-C6 y BLE nativo** es suficiente. No se portará ni se investigará más `lx_bt_usb.c`, `lx_bt_speaker.c` ni `lx_bt_pads.c`.
- **DevLink / streaming de PAPPs a PSRAM**: fuera de interés para CBDos.
