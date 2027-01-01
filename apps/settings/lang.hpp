#pragma once

#include "cbdos/language.hpp"
#include <cstdint>

namespace cbdos {
namespace apps {
namespace settings {
namespace lang {

enum class Key : uint16_t {
    APP_CONFIG,
    CFG_TITLE,
    CFG_SYS_POWER,
    CFG_SYS_POWER_SUB,
    CFG_NET,
    CFG_NET_SUB,
    CFG_DATETIME,
    CFG_DATETIME_SUB,
    CFG_STORAGE,
    CFG_STORAGE_SUB,
    CFG_WALLPAPER,
    CFG_WALLPAPER_SUB,
    CFG_SYSTEM,
    CFG_SYSTEM_SUB,
    CFG_ABOUT,
    CFG_ABOUT_SUB,
    CFG_RESET_NVS,
    CFG_RESET_NVS_SUB,
    CFG_RESET_COUNTDOWN,
    CFG_NVS_CLEARED,
    CFG_USB_MODE,
    CFG_USB_HID_SUB,
    CFG_USB_HOST_SUB,
    CFG_LANGUAGE,
    CFG_LANG_SUB_ES,
    CFG_LANG_SUB_EN,
    ST_FLASH_TITLE,
    ST_SYSTEM,
    ST_USED_FMT,
    ST_SD_TITLE,
    ST_MOUNTED,
    ST_NOTFOUND,
    ST_FREE_GB,
    ST_FREE_MB,
    ST_INSERT,
    ST_RELOAD,
    ST_EJECT,
    ST_FORMAT,
    ST_USB_TITLE,
    ST_STANDBY,
    ST_USB_SUB,
    ST_MOUNTED_OK,
    ST_NO_SD,
    ST_UNMOUNT_OK,
    ST_UNMOUNT_ERR,
    ST_FMT_TITLE,
    ST_FMT_TEXT,
    ST_FMT_BTN,
    ST_CANCEL,
    ST_FORMATTING,
    ST_FMT_OK,
    ST_FMT_ERR,
    NET_SLOT0,
    NET_MODE,
    NET_MODES,
    NET_CH,
    NET_TX,
    NET_SWEEP,
    NET_SWEEP_IDLE,
    NET_SCAN,
    NET_SCAN_IDLE,
    NET_RADIO_ON,
    NET_RADIO_OFF,
    NET_MODE_SAVED,
    NET_SCANNING,
    NET_NO_APS,
    NET_CONNECT_TO,
    NET_PASS_PH,
    NET_CONNECT,
    NET_CONNECTING,
    NET_SWEEPING,
    NET_SWEEP_DONE,
    NET_SLOT1,
    NET_BP_OFF,
    NET_BP_ON,
    NET_SLOT2,
    NET_USB_INFO,
    NET_USB_MODEM,
    NET_USB_OFF,
    PWR_SEC1,
    PWR_TIMEOUT,
    PWR_TIMEOUTS,
    PWR_SEC2,
    PWR_BTN_SCR_OFF,
    PWR_BTN_LIGHT,
    PWR_BTN_DEEP,
    PWR_BTN_RESTART,
    PWR_TOAST_SCR_OFF,
    PWR_TOAST_LIGHT,
    PWR_TOAST_DEEP,
    PWR_TOAST_RESTART,
    PWR_TOAST_TOUT_OFF,
    PWR_TOAST_TOUT_ON,
    TIME_TZ,
    TIME_DST,
    TIME_DST_SUB,
    TIME_NTP,
    TIME_NTP_SUB,
    TIME_NTP_SRV,
    TIME_SAVE,
    TIME_SYNC_NOW,
    TIME_ST_WIFI,
    TIME_ST_TOWER,
    TIME_ST_RTC,
    TIME_ST_LOCAL,
    TIME_ST_UNSYNC,
    TIME_RTC_OK,
    TIME_RTC_VLF,
    TIME_RTC_NONE,
    TIME_MANUAL_TITLE,
    TIME_MANUAL_APPLY,
    TIME_MANUAL_APPLIED,
    TIME_MANUAL_APPLIED_RTC,
    CFG_USB_SUB_FIDO,
    CFG_USB_SUB_CDC,
    PWR_BTN_BOOTLOADER,
    PWR_BOOTLOADER_TITLE,
    PWR_BOOTLOADER_DESC,
    PWR_BOOTLOADER_HINT,
    SEC_ENTER_PIN,
    SEC_CHANGE_PIN,
    SEC_NEW_PIN,
    SEC_POLICY_TITLE,
    SEC_POLICY_DISABLED,
    SEC_POLICY_LOCKSCREEN,
    SEC_POLICY_SETTINGS,
    SEC_STATUS_DEFAULT_PIN,
    SEC_STATUS_CUSTOM_PIN,
    SEC_BTN_LOCK_NOW,
    SEC_TOAST_PIN_SAVED,
    SEC_TOAST_POL_SAVED,
    CFG_PERMISSIONS,
    CFG_PERMISSIONS_SUB,
    PERM_POLICY_ASK,
    PERM_POLICY_PER_APP,
    PERM_POLICY_BLOCKED,
    PERM_IN_USE_FMT,
    PERM_CUT_NOW,
    PERM_NO_RULES,
    PERM_RULE_ASK,
    PERM_RULE_ALLOW,
    PERM_RULE_DENY,
    PERM_TOAST_POLICY,
    PERM_TOAST_CUT,
    PERM_TOAST_RULE_UPD,
    PERM_TOAST_RULE_DEL,
    COUNT
};

inline const char* tr(Key id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    if (isEn) {
        switch (id) {
            case Key::APP_CONFIG: return "Control Panel";
            case Key::CFG_TITLE: return "Control Panel";
            case Key::CFG_SYS_POWER: return "System & Power";
            case Key::CFG_SYS_POWER_SUB: return "Shutdown, reboot, standby and auto-sleep";
            case Key::CFG_NET: return "Networks & Interfaces";
            case Key::CFG_NET_SUB: return "Wi-Fi, ESP-NOW, LoRa and Hardware Slots";
            case Key::CFG_DATETIME: return "Date & Time";
            case Key::CFG_DATETIME_SUB: return "Timezone, daylight saving and NTP";
            case Key::CFG_STORAGE: return "Storage";
            case Key::CFG_STORAGE_SUB: return "MicroSD, Flash and USB management";
            case Key::CFG_WALLPAPER: return "Wallpaper";
            case Key::CFG_WALLPAPER_SUB: return "Choose wallpaper from SD or Flash";
            case Key::CFG_SYSTEM: return "System";
            case Key::CFG_SYSTEM_SUB: return "Hardware and memory diagnostics";
            case Key::CFG_ABOUT: return "About CBDos";
            case Key::CFG_ABOUT_SUB: return "v0.2.7, GPLv3 License and Repo";
            case Key::CFG_RESET_NVS: return "Reset NVS";
            case Key::CFG_RESET_NVS_SUB: return "Hold 3s to erase";
            case Key::CFG_RESET_COUNTDOWN: return "Release to cancel (%.1fs)";
            case Key::CFG_NVS_CLEARED: return "NVS fully erased";
            case Key::CFG_USB_MODE: return "USB Mode";
            case Key::CFG_USB_HID_SUB: return "Current: Keyboard/Mouse (HID)";
            case Key::CFG_USB_HOST_SUB: return "Current: USB Host (Modem/CDC)";
            case Key::CFG_LANGUAGE: return "Language";
            case Key::CFG_LANG_SUB_ES: return "Actual: Espanol (tocar para elegir)";
            case Key::CFG_LANG_SUB_EN: return "Current: English (tap to choose)";
            case Key::ST_FLASH_TITLE: return "Internal Flash (NOR)";
            case Key::ST_SYSTEM: return "SYSTEM";
            case Key::ST_USED_FMT: return "Used: %.1f MB / Total: %.1f MB (%.0f%%)";
            case Key::ST_SD_TITLE: return "MicroSD Card";
            case Key::ST_MOUNTED: return "MOUNTED";
            case Key::ST_NOTFOUND: return "NOT FOUND";
            case Key::ST_FREE_GB: return "Free: %.2f GB / Total: %.2f GB (FAT32/exFAT)";
            case Key::ST_FREE_MB: return "Free: %.1f MB / Total: %.1f MB (FAT32)";
            case Key::ST_INSERT: return "Insert a FAT32-formatted MicroSD card.";
            case Key::ST_RELOAD: return "Reload";
            case Key::ST_EJECT: return "Eject";
            case Key::ST_FORMAT: return "Format";
            case Key::ST_USB_TITLE: return "USB Storage (HS)";
            case Key::ST_STANDBY: return "STANDBY";
            case Key::ST_USB_SUB: return "USB OTG port ready for Mass Storage (MSC) drives.";
            case Key::ST_MOUNTED_OK: return "MicroSD detected and mounted";
            case Key::ST_NO_SD: return "No MicroSD card detected";
            case Key::ST_UNMOUNT_OK: return "MicroSD safely unmounted";
            case Key::ST_UNMOUNT_ERR: return "Error unmounting MicroSD";
            case Key::ST_FMT_TITLE: return "Format MicroSD";
            case Key::ST_FMT_TEXT: return "Format MicroSD to FAT32?\n\nWARNING: all files will be erased.";
            case Key::ST_FMT_BTN: return "Format";
            case Key::ST_CANCEL: return "Cancel";
            case Key::ST_FORMATTING: return "Formatting to FAT32...";
            case Key::ST_FMT_OK: return "MicroSD formatted and mounted OK!";
            case Key::ST_FMT_ERR: return "Error formatting MicroSD";
            case Key::NET_SLOT0: return "Slot 0: Integrated Radio";
            case Key::NET_MODE: return "Operating Mode:";
            case Key::NET_MODES: return "ESP-NOW Normal\nESP-NOW LR\nWi-Fi Internet (STA)\nWi-Fi SoftAP\nOff";
            case Key::NET_CH: return "RF Channel: %u";
            case Key::NET_TX: return "TX Power: +%d dBm";
            case Key::NET_SWEEP: return "Scan Channels (1..13)";
            case Key::NET_SWEEP_IDLE: return "";
            case Key::NET_SCAN: return "Scan Wi-Fi Networks";
            case Key::NET_SCAN_IDLE: return "";
            case Key::NET_RADIO_ON: return "Radio On";
            case Key::NET_RADIO_OFF: return "Radio Off";
            case Key::NET_MODE_SAVED: return "Radio Mode Saved";
            case Key::NET_SCANNING: return "Scanning Wi-Fi networks...";
            case Key::NET_NO_APS: return "No nearby Wi-Fi networks found.";
            case Key::NET_CONNECT_TO: return "Connect to %s";
            case Key::NET_PASS_PH: return "Wi-Fi Password";
            case Key::NET_CONNECT: return "Connect";
            case Key::NET_CONNECTING: return "Connecting to Wi-Fi...";
            case Key::NET_SWEEPING: return "Sweeping 1..13...";
            case Key::NET_SWEEP_DONE: return "Sweep done: %zu nodes found";
            case Key::NET_SLOT1: return "Slot 1: LoRa Backpack (JP1)";
            case Key::NET_BP_OFF: return "Disconnected";
            case Key::NET_BP_ON: return "LoRa Backpack SX1262 Connected (915 MHz)";
            case Key::NET_SLOT2: return "Slot 2: USB Radio Modem (OTG)";
            case Key::NET_USB_INFO: return "Modem: %s | Mode: %s\nRF Channel: %u | MAC: %s";
            case Key::NET_USB_MODEM: return "USB Modem";
            case Key::NET_USB_OFF: return "Disconnected";
            case Key::PWR_SEC1: return "Idle Battery Saver:";
            case Key::PWR_TIMEOUT: return "Screen Auto-Off";
            case Key::PWR_TIMEOUTS: return "Disabled\n1 Minute\n3 Minutes\n5 Minutes\n10 Minutes";
            case Key::PWR_SEC2: return "Power Actions:";
            case Key::PWR_BTN_SCR_OFF: return "Turn Off Screen (Keep tasks running)";
            case Key::PWR_BTN_LIGHT: return "Light Sleep";
            case Key::PWR_BTN_DEEP: return "Deep Sleep (LP Core)";
            case Key::PWR_BTN_RESTART: return "Restart System (Reboot)";
            case Key::PWR_TOAST_SCR_OFF: return "Screen Off (Tap to wake)";
            case Key::PWR_TOAST_LIGHT: return "Entering Light Sleep...";
            case Key::PWR_TOAST_DEEP: return "Entering Deep Sleep...";
            case Key::PWR_TOAST_RESTART: return "Restarting system...";
            case Key::PWR_TOAST_TOUT_OFF: return "Screen Auto-Off Disabled";
            case Key::PWR_TOAST_TOUT_ON: return "Screen Auto-Off: %u min";
            case Key::TIME_TZ: return "Timezone:";
            case Key::TIME_DST: return "Daylight Saving Time (DST)";
            case Key::TIME_DST_SUB: return "Move forward 1 hour (+3600s)";
            case Key::TIME_NTP: return "Unified Auto-Sync";
            case Key::TIME_NTP_SUB: return "Wi-Fi (Internet) or Federated Tower Beacons";
            case Key::TIME_NTP_SRV: return "NTP Time Server:";
            case Key::TIME_SAVE: return "Save Settings";
            case Key::TIME_SYNC_NOW: return "Sync Now";
            case Key::TIME_ST_WIFI: return "Synced (Wi-Fi SNTP)";
            case Key::TIME_ST_TOWER: return "Synced (Tower/Gateway)";
            case Key::TIME_ST_RTC: return "Synced (Hardware RTC)";
            case Key::TIME_ST_LOCAL: return "Synced (Local)";
            case Key::TIME_ST_UNSYNC: return "Unsynced / Local clock";
            case Key::TIME_RTC_OK: return "Hardware RTC: Active";
            case Key::TIME_RTC_VLF: return "Hardware RTC: Battery/VLF unset";
            case Key::TIME_RTC_NONE: return "Hardware RTC: Not present";
            case Key::TIME_MANUAL_TITLE: return "Manual Date & Time:";
            case Key::TIME_MANUAL_APPLY: return "Apply Date & Time";
            case Key::TIME_MANUAL_APPLIED: return "Date and time updated";
            case Key::TIME_MANUAL_APPLIED_RTC: return "Date, time and RTC updated";
            case Key::CFG_USB_SUB_FIDO: return "Current: FIDO2 Key";
            case Key::CFG_USB_SUB_CDC: return "Current: CDC Console";
            case Key::PWR_BTN_BOOTLOADER: return "Bootloader Mode (Flasher)";
            case Key::PWR_BOOTLOADER_TITLE: return "BOOTLOADER MODE";
            case Key::PWR_BOOTLOADER_DESC: return "Waiting for USB firmware flash (esptool)...";
            case Key::PWR_BOOTLOADER_HINT: return "USB port active  ·  Press RST to exit";
            case Key::SEC_ENTER_PIN: return "Enter PIN";
            case Key::SEC_CHANGE_PIN: return "Change PIN";
            case Key::SEC_NEW_PIN: return "New PIN (4 digits)";
            case Key::SEC_POLICY_TITLE: return "Lock";
            case Key::SEC_POLICY_DISABLED: return "Disabled";
            case Key::SEC_POLICY_LOCKSCREEN: return "Screen Lock";
            case Key::SEC_POLICY_SETTINGS: return "Settings Only";
            case Key::SEC_STATUS_DEFAULT_PIN: return "Default PIN (1234)";
            case Key::SEC_STATUS_CUSTOM_PIN: return "Custom PIN";
            case Key::SEC_BTN_LOCK_NOW: return "Lock Now";
            case Key::SEC_TOAST_PIN_SAVED: return "PIN saved";
            case Key::SEC_TOAST_POL_SAVED: return "Lock updated";
            case Key::CFG_PERMISSIONS: return "Permissions & Privacy";
            case Key::CFG_PERMISSIONS_SUB: return "Camera, Mic, HID, Network and JP1 access";
            case Key::PERM_POLICY_ASK: return "Ask every time";
            case Key::PERM_POLICY_PER_APP: return "Per app";
            case Key::PERM_POLICY_BLOCKED: return "Blocked";
            case Key::PERM_IN_USE_FMT: return "Active: %s";
            case Key::PERM_CUT_NOW: return "Cut now";
            case Key::PERM_NO_RULES: return "No saved native app rules";
            case Key::PERM_RULE_ASK: return "Ask";
            case Key::PERM_RULE_ALLOW: return "Allow";
            case Key::PERM_RULE_DENY: return "Deny";
            case Key::PERM_TOAST_POLICY: return "Policy updated";
            case Key::PERM_TOAST_CUT: return "Active access revoked";
            case Key::PERM_TOAST_RULE_UPD: return "Rule updated";
            case Key::PERM_TOAST_RULE_DEL: return "Rule removed";
            default: break;
        }
    }
    switch (id) {
        case Key::APP_CONFIG: return "Panel de Control";
        case Key::CFG_TITLE: return "Panel de Control";
        case Key::CFG_SYS_POWER: return "Sistema y Energia";
        case Key::CFG_SYS_POWER_SUB: return "Apagado, reinicio, standby y auto-suspension";
        case Key::CFG_NET: return "Redes e Interfaces";
        case Key::CFG_NET_SUB: return "Wi-Fi, ESP-NOW, LoRa y Ranuras de Hardware";
        case Key::CFG_DATETIME: return "Fecha y Hora";
        case Key::CFG_DATETIME_SUB: return "Zona horaria, horario de verano y NTP";
        case Key::CFG_STORAGE: return "Almacenamiento";
        case Key::CFG_STORAGE_SUB: return "Gestion de MicroSD, Flash y USB";
        case Key::CFG_WALLPAPER: return "Fondo de Pantalla";
        case Key::CFG_WALLPAPER_SUB: return "Elegir wallpaper de SD o Flash";
        case Key::CFG_SYSTEM: return "Sistema";
        case Key::CFG_SYSTEM_SUB: return "Diagnostico de hardware y memoria";
        case Key::CFG_ABOUT: return "Acerca de CBDos";
        case Key::CFG_ABOUT_SUB: return "v0.2.7, Licencia GPLv3 y Repo";
        case Key::CFG_RESET_NVS: return "Resetear NVS";
        case Key::CFG_RESET_NVS_SUB: return "Manten presionado 3s para borrar";
        case Key::CFG_RESET_COUNTDOWN: return "Soltar para cancelar (%.1fs)";
        case Key::CFG_NVS_CLEARED: return "NVS borrado completamente";
        case Key::CFG_USB_MODE: return "Modo USB";
        case Key::CFG_USB_HID_SUB: return "Actual: Teclado/Raton (HID)";
        case Key::CFG_USB_HOST_SUB: return "Actual: USB Host (Modem/CDC)";
        case Key::CFG_LANGUAGE: return "Idioma";
        case Key::CFG_LANG_SUB_ES: return "Actual: Espanol (tocar para elegir)";
        case Key::CFG_LANG_SUB_EN: return "Current: English (tap to choose)";
        case Key::ST_FLASH_TITLE: return "Flash Interna (NOR)";
        case Key::ST_SYSTEM: return "SISTEMA";
        case Key::ST_USED_FMT: return "Usado: %.1f MB / Total: %.1f MB (%.0f%%)";
        case Key::ST_SD_TITLE: return "Tarjeta MicroSD";
        case Key::ST_MOUNTED: return "MONTADA";
        case Key::ST_NOTFOUND: return "NO DETECTADA";
        case Key::ST_FREE_GB: return "Libre: %.2f GB / Total: %.2f GB (FAT32/exFAT)";
        case Key::ST_FREE_MB: return "Libre: %.1f MB / Total: %.1f MB (FAT32)";
        case Key::ST_INSERT: return "Inserta una tarjeta MicroSD formateada en FAT32.";
        case Key::ST_RELOAD: return "Recargar";
        case Key::ST_EJECT: return "Expulsar";
        case Key::ST_FORMAT: return "Formato";
        case Key::ST_USB_TITLE: return "Almacenamiento USB (HS)";
        case Key::ST_STANDBY: return "EN ESPERA";
        case Key::ST_USB_SUB: return "Puerto USB OTG listo para unidades Mass Storage (MSC).";
        case Key::ST_MOUNTED_OK: return "MicroSD detectada y montada";
        case Key::ST_NO_SD: return "No se detecto tarjeta MicroSD";
        case Key::ST_UNMOUNT_OK: return "MicroSD desmontada con seguridad";
        case Key::ST_UNMOUNT_ERR: return "Error al desmontar MicroSD";
        case Key::ST_FMT_TITLE: return "Formatear MicroSD";
        case Key::ST_FMT_TEXT: return "Formatear la MicroSD a FAT32?\n\nADVERTENCIA: se eliminaran todos los archivos.";
        case Key::ST_FMT_BTN: return "Formatear";
        case Key::ST_CANCEL: return "Cancelar";
        case Key::ST_FORMATTING: return "Formateando a FAT32...";
        case Key::ST_FMT_OK: return "MicroSD formateada y montada OK!";
        case Key::ST_FMT_ERR: return "Error al formatear MicroSD";
        case Key::NET_SLOT0: return "Slot 0: Radio Integrada";
        case Key::NET_MODE: return "Modo Operativo:";
        case Key::NET_MODES: return "ESP-NOW Normal\nESP-NOW LR\nWi-Fi Internet (STA)\nWi-Fi SoftAP\nApagada (OFF)";
        case Key::NET_CH: return "Canal RF: %u";
        case Key::NET_TX: return "Potencia TX: +%d dBm";
        case Key::NET_SWEEP: return "Escanear Canales (1..13)";
        case Key::NET_SWEEP_IDLE: return "";
        case Key::NET_SCAN: return "Buscar Redes Wi-Fi";
        case Key::NET_SCAN_IDLE: return "";
        case Key::NET_RADIO_ON: return "Radio Encendida";
        case Key::NET_RADIO_OFF: return "Radio Apagada";
        case Key::NET_MODE_SAVED: return "Modo de Radio Guardado";
        case Key::NET_SCANNING: return "Escaneando redes Wi-Fi...";
        case Key::NET_NO_APS: return "No se detectaron redes Wi-Fi cercanas.";
        case Key::NET_CONNECT_TO: return "Conectar a %s";
        case Key::NET_PASS_PH: return "Contrasena Wi-Fi";
        case Key::NET_CONNECT: return "Conectar";
        case Key::NET_CONNECTING: return "Conectando a Wi-Fi...";
        case Key::NET_SWEEPING: return "Realizando barrido 1..13...";
        case Key::NET_SWEEP_DONE: return "Barrido completado: %zu nodos detectados";
        case Key::NET_SLOT1: return "Slot 1: Mochila LoRa (JP1)";
        case Key::NET_BP_OFF: return "Desconectada";
        case Key::NET_BP_ON: return "Mochila LoRa SX1262 Conectada (915 MHz)";
        case Key::NET_SLOT2: return "Slot 2: Modem USB Radio (OTG)";
        case Key::NET_USB_INFO: return "Modem: %s | Modo: %s\nCanal RF: %u | MAC: %s";
        case Key::NET_USB_MODEM: return "Modem USB";
        case Key::NET_USB_OFF: return "Desconectado";
        case Key::PWR_SEC1: return "Ahorro de Bateria por Inactividad:";
        case Key::PWR_TIMEOUT: return "Auto-Apagado de Pantalla";
        case Key::PWR_TIMEOUTS: return "Desactivado\n1 Minuto\n3 Minutos\n5 Minutos\n10 Minutos";
        case Key::PWR_SEC2: return "Acciones de Energia:";
        case Key::PWR_BTN_SCR_OFF: return "Apagar Pantalla (Mantener tareas fondo)";
        case Key::PWR_BTN_LIGHT: return "Suspensión (Light Sleep)";
        case Key::PWR_BTN_DEEP: return "Suspensión Profunda (Deep Sleep - LP Core)";
        case Key::PWR_BTN_RESTART: return "Reiniciar Sistema (Reboot)";
        case Key::PWR_TOAST_SCR_OFF: return "Pantalla Apagada (Toque para encender)";
        case Key::PWR_TOAST_LIGHT: return "Entrando a Suspensión (Light Sleep)...";
        case Key::PWR_TOAST_DEEP: return "Entrando a Suspensión Profunda (Deep Sleep)...";
        case Key::PWR_TOAST_RESTART: return "Reiniciando sistema...";
        case Key::PWR_TOAST_TOUT_OFF: return "Auto-Apagado de Pantalla Desactivado";
        case Key::PWR_TOAST_TOUT_ON: return "Auto-Apagado Pantalla: %u min";
        case Key::TIME_TZ: return "Zona Horaria (Huso Horario):";
        case Key::TIME_DST: return "Horario de Verano (DST)";
        case Key::TIME_DST_SUB: return "Adelanta 1 hora (+3600s)";
        case Key::TIME_NTP: return "Sincronizacion Automatica Unificada";
        case Key::TIME_NTP_SUB: return "Wi-Fi (Internet) o Balizas de Torre Federadas";
        case Key::TIME_NTP_SRV: return "Servidor de Tiempo NTP:";
        case Key::TIME_SAVE: return "Guardar Ajustes";
        case Key::TIME_SYNC_NOW: return "Sincronizar Ahora";
        case Key::TIME_ST_WIFI: return "Sincronizado (Wi-Fi SNTP)";
        case Key::TIME_ST_TOWER: return "Sincronizado (Torre/Gateway)";
        case Key::TIME_ST_RTC: return "Sincronizado (RTC Hardware)";
        case Key::TIME_ST_LOCAL: return "Sincronizado (Local)";
        case Key::TIME_ST_UNSYNC: return "Sin sincronizar / Reloj local";
        case Key::TIME_RTC_OK: return "RTC Hardware: Activo";
        case Key::TIME_RTC_VLF: return "RTC Hardware: Sin hora valida (VLF)";
        case Key::TIME_RTC_NONE: return "RTC Hardware: No disponible";
        case Key::TIME_MANUAL_TITLE: return "Ajuste Manual de Fecha y Hora:";
        case Key::TIME_MANUAL_APPLY: return "Aplicar Fecha y Hora";
        case Key::TIME_MANUAL_APPLIED: return "Fecha y hora actualizadas";
        case Key::TIME_MANUAL_APPLIED_RTC: return "Fecha, hora y RTC actualizados";
        case Key::CFG_USB_SUB_FIDO: return "Actual: Llave FIDO2";
        case Key::CFG_USB_SUB_CDC: return "Actual: Consola CDC";
        case Key::PWR_BTN_BOOTLOADER: return "Modo Bootloader (Flasheo)";
        case Key::PWR_BOOTLOADER_TITLE: return "MODO BOOTLOADER";
        case Key::PWR_BOOTLOADER_DESC: return "Esperando nuevo firmware por USB (esptool)...";
        case Key::PWR_BOOTLOADER_HINT: return "Puerto USB activo  ·  Pulsa RST para salir";
        case Key::SEC_ENTER_PIN: return "Ingresar PIN";
        case Key::SEC_CHANGE_PIN: return "Cambiar PIN";
        case Key::SEC_NEW_PIN: return "Nuevo PIN (4 digitos)";
        case Key::SEC_POLICY_TITLE: return "Bloqueo";
        case Key::SEC_POLICY_DISABLED: return "Desactivado";
        case Key::SEC_POLICY_LOCKSCREEN: return "Bloqueo de Pantalla";
        case Key::SEC_POLICY_SETTINGS: return "Solo Ajustes";
        case Key::SEC_STATUS_DEFAULT_PIN: return "PIN por defecto (1234)";
        case Key::SEC_STATUS_CUSTOM_PIN: return "PIN personalizado";
        case Key::SEC_BTN_LOCK_NOW: return "Bloquear Ahora";
        case Key::SEC_TOAST_PIN_SAVED: return "PIN guardado";
        case Key::SEC_TOAST_POL_SAVED: return "Bloqueo actualizado";
        case Key::CFG_PERMISSIONS: return "Permisos y Privacidad";
        case Key::CFG_PERMISSIONS_SUB: return "Acceso a Camara, Mic, HID, Red y JP1";
        case Key::PERM_POLICY_ASK: return "Preguntar";
        case Key::PERM_POLICY_PER_APP: return "Por app";
        case Key::PERM_POLICY_BLOCKED: return "Bloqueado";
        case Key::PERM_IN_USE_FMT: return "En uso: %s";
        case Key::PERM_CUT_NOW: return "Cortar ahora";
        case Key::PERM_NO_RULES: return "Sin reglas guardadas de apps nativas";
        case Key::PERM_RULE_ASK: return "Preguntar";
        case Key::PERM_RULE_ALLOW: return "Permitir";
        case Key::PERM_RULE_DENY: return "Denegar";
        case Key::PERM_TOAST_POLICY: return "Politica actualizada";
        case Key::PERM_TOAST_CUT: return "Acceso activo cortado";
        case Key::PERM_TOAST_RULE_UPD: return "Regla actualizada";
        case Key::PERM_TOAST_RULE_DEL: return "Regla eliminada";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace settings
} // namespace apps
} // namespace cbdos
