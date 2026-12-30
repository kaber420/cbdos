#pragma once
// Fase 1 i18n ES-EN — Solo ejecutable (PLAN_FASE1_I18N_ES_EN.md).
// Tablas ES/EN compiladas en Flash. Sin SD, sin LoRa/BBS.
// Reserva TLV: E0 = UI. Los valores de StrId son futuros param_id E0:
// NUNCA renumerar, solo anadir al final.

#include <cstdint>

namespace cbdos {
namespace lang {

enum class Lang : uint8_t {
    ES = 0,
    EN = 1,
};

// Valores fijos = futuro E0:param_id.
enum class StrId : uint16_t {
    // Dashboard (view + 17 apps)
    STR_DASHBOARD = 0x0000,
    STR_APP_BROWSER = 0x0001, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_GALLERY = 0x0002, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_FILES = 0x0003, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_UTILITIES = 0x0004, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_CARTRIDGE = 0x0005, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_LUA = 0x0006, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_EDITOR = 0x0007, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_RADIO = 0x0008, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_FLASHER = 0x0009, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_TERMINAL = 0x000A, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_HID = 0x000B, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_MESHCORE = 0x000C, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_RECORDER = 0x000D, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_MUSIC = 0x000E, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_KERBEROS = 0x000F, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_LOTTIE = 0x0010, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_APP_CONFIG = 0x0011, // DEPRECATED: migrado a apps/ - Reservado TLV

    // Config
    STR_CFG_TITLE = 0x0012,
    STR_CFG_SYS_POWER = 0x0013, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_SYS_POWER_SUB = 0x0014, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_NET = 0x0015, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_NET_SUB = 0x0016, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_DATETIME = 0x0017, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_DATETIME_SUB = 0x0018, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_STORAGE = 0x0019, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_STORAGE_SUB = 0x001A, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_WALLPAPER = 0x001B, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_WALLPAPER_SUB = 0x001C, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_SYSTEM = 0x001D, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_SYSTEM_SUB = 0x001E, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_ABOUT = 0x001F, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_ABOUT_SUB = 0x0020, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_RESET_NVS = 0x0021, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_RESET_NVS_SUB = 0x0022, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_RESET_COUNTDOWN = 0x0023, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_NVS_CLEARED = 0x0024, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_USB_MODE = 0x0025,
    STR_CFG_USB_HID_SUB = 0x0026, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_USB_HOST_SUB = 0x0027, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_USB_TO_HID = 0x0028,
    STR_CFG_USB_TO_HOST = 0x0029,
    STR_CFG_LANGUAGE = 0x002A,
    STR_CFG_LANG_SUB_ES = 0x002B, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_LANG_SUB_EN = 0x002C, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_LANG_TO_EN = 0x002D,
    STR_CFG_LANG_TO_ES = 0x002E,

    // About
    STR_ABOUT_TITLE = 0x002F,
    STR_ABOUT_VERSION = 0x0030,
    STR_ABOUT_AUTHOR = 0x0031,
    STR_ABOUT_REPO = 0x0032,
    STR_ABOUT_WEBSITE = 0x0033,
    STR_ABOUT_LICENSE = 0x0034,
    STR_ABOUT_LICENSE_LINK = 0x0035,
    STR_ABOUT_HW = 0x0036,
    STR_ABOUT_CLOSE = 0x0037,

    // MusicPlayer (DEPRECATED: migrado a apps/main/music/lang.hpp - Reservado TLV)
    STR_MUSIC_TITLE = 0x0038,        // DEPRECATED
    STR_MUSIC_SELECT = 0x0039,       // DEPRECATED
    STR_MUSIC_GREET = 0x003A,        // DEPRECATED
    STR_MUSIC_EMPTY = 0x003B,        // DEPRECATED
    STR_MUSIC_VIEW_PLAYER = 0x003C,  // DEPRECATED
    STR_MUSIC_VIEW_LIST = 0x003D,    // DEPRECATED
    STR_MUSIC_PLAYING = 0x003E,      // DEPRECATED
    STR_MUSIC_PAUSED = 0x003F,       // DEPRECATED

    // Selector de idioma (modal)
    STR_LANG_SPANISH = 0x0040,  // "Espanol" (igual en ambos; sin ñ por montserrat)
    STR_LANG_ENGLISH = 0x0041,  // "English" (igual en ambos)

    // WiFiConfig
    STR_WIFI_TITLE = 0x0042, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_WIFI_ENABLE = 0x0043, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_WIFI_ENABLED = 0x0044, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_WIFI_DISABLED = 0x0045, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_WIFI_SSID = 0x0046, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_WIFI_STATIC = 0x0047, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_WIFI_IP = 0x0048, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_WIFI_SAVE = 0x0049, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_WIFI_SAVED = 0x004A, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_WIFI_SAVE_ERR = 0x004B, // DEPRECATED: migrado a apps/ - Reservado TLV

    // StorageConfig
    STR_ST_FLASH_TITLE = 0x004C, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_SYSTEM = 0x004D, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_USED_FMT = 0x004E, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_SD_TITLE = 0x004F, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_MOUNTED = 0x0050, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_NOTFOUND = 0x0051, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_FREE_GB = 0x0052, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_FREE_MB = 0x0053, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_INSERT = 0x0054, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_RELOAD = 0x0055, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_EJECT = 0x0056, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_FORMAT = 0x0057, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_USB_TITLE = 0x0058, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_STANDBY = 0x0059, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_USB_SUB = 0x005A, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_MOUNTED_OK = 0x005B, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_NO_SD = 0x005C, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_UNMOUNT_OK = 0x005D, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_UNMOUNT_ERR = 0x005E, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_FMT_TITLE = 0x005F, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_FMT_TEXT = 0x0060, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_FMT_BTN = 0x0061, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_CANCEL = 0x0062, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_FORMATTING = 0x0063, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_FMT_OK = 0x0064, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_ST_FMT_ERR = 0x0065, // DEPRECATED: migrado a apps/ - Reservado TLV

    // NetworkManager (radio slots + Wi-Fi STA + LoRa backpack + USB modem)
    STR_NET_SLOT0 = 0x0066, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_MODE = 0x0067, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_MODES = 0x0068, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_CH = 0x0069, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_TX = 0x006A, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_SWEEP = 0x006B, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_SWEEP_IDLE = 0x006C, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_SCAN = 0x006D, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_SCAN_IDLE = 0x006E, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_RADIO_ON = 0x006F, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_RADIO_OFF = 0x0070, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_MODE_SAVED = 0x0071, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_SCANNING = 0x0072, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_NO_APS = 0x0073, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_CONNECT_TO = 0x0074, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_PASS_PH = 0x0075, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_CONNECT = 0x0076, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_CONNECTING = 0x0077, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_SWEEPING = 0x0078, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_SWEEP_DONE = 0x0079, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_SLOT1 = 0x007A, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_BP_OFF = 0x007B, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_BP_ON = 0x007C, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_SLOT2 = 0x007D, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_USB_INFO = 0x007E, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_USB_MODEM = 0x007F, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_NET_USB_OFF = 0x0080, // DEPRECATED: migrado a apps/ - Reservado TLV

    // PowerConfig
    STR_PWR_SEC1 = 0x0081, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_TIMEOUT = 0x0082, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_TIMEOUTS = 0x0083, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_SEC2 = 0x0084, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_BTN_SCR_OFF = 0x0085, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_BTN_LIGHT = 0x0086, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_BTN_DEEP = 0x0087, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_BTN_RESTART = 0x0088, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_TOAST_SCR_OFF = 0x0089, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_TOAST_LIGHT = 0x008A, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_TOAST_DEEP = 0x008B, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_TOAST_RESTART = 0x008C, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_TOAST_TOUT_OFF = 0x008D, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_TOAST_TOUT_ON = 0x008E, // DEPRECATED: migrado a apps/ - Reservado TLV

    // TimeConfig
    STR_TIME_TZ = 0x008F, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_TIME_DST = 0x0090, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_TIME_DST_SUB = 0x0091, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_TIME_NTP = 0x0092, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_TIME_NTP_SUB = 0x0093, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_TIME_NTP_SRV = 0x0094, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_TIME_SAVE = 0x0095, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_TIME_SYNC_NOW = 0x0096, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_TIME_ST_WIFI = 0x0097, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_TIME_ST_TOWER = 0x0098, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_TIME_ST_LOCAL = 0x0099, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_TIME_ST_UNSYNC = 0x009A, // DEPRECATED: migrado a apps/ - Reservado TLV

    // FileManager (DEPRECATED: migrado a apps/main/files/lang.hpp - Reservado TLV)
    STR_FILE_CALC = 0x009B,          // DEPRECATED
    STR_FILE_EMPTY_DEL = 0x009C,     // DEPRECATED
    STR_FILE_EMPTY = 0x009D,         // DEPRECATED
    STR_FILE_DIR = 0x009E,           // DEPRECATED
    STR_FILE_CANCEL = 0x009F,        // DEPRECATED
    STR_FILE_DEL_BTN = 0x00A0,       // DEPRECATED
    STR_FILE_DEL_TITLE = 0x00A1,     // DEPRECATED
    STR_FILE_FOR_TITLE = 0x00A2,     // DEPRECATED
    STR_FILE_BACKUP_FLASH = 0x00A3,  // DEPRECATED
    STR_FILE_RESTORE_SD = 0x00A4,    // DEPRECATED
    STR_FILE_CLOSE = 0x00A5,         // DEPRECATED

    // TextEditor (DEPRECATED: migrado a apps/main/editor/lang.hpp - Reservado TLV)
    STR_TXT_SAVE_AS = 0x00A6,        // DEPRECATED
    STR_TXT_FLASH = 0x00A7,          // DEPRECATED
    STR_TXT_SD = 0x00A8,             // DEPRECATED
    STR_TXT_CANCEL = 0x00A9,         // DEPRECATED
    STR_TXT_SAVE = 0x00AA,           // DEPRECATED
    STR_TXT_OPEN = 0x00AB,           // DEPRECATED
    STR_TXT_EMPTY = 0x00AC,          // DEPRECATED

    // Lote 1 Fase 3
    STR_TERM_TITLE = 0x00AD, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_TERM_MODE = 0x00AE, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_TERM_MODE_UART = 0x00AF, // DEPRECATED: migrado a apps/ - Reservado TLV

    STR_UTIL_TITLE = 0x00B0, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_UTIL_NOTES = 0x00B1, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_UTIL_CALC = 0x00B2, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_UTIL_SW = 0x00B3, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_UTIL_POMO = 0x00B4, // DEPRECATED: migrado a apps/ - Reservado TLV

    STR_FLASH_TITLE = 0x00B5, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_FLASH_TARGET = 0x00B6, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_FLASH_FIRMWARE = 0x00B7, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_FLASH_SELECT_BIN = 0x00B8, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_FLASH_BTN_FLASH = 0x00B9, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_FLASH_BTN_VERIFY = 0x00BA, // DEPRECATED: migrado a apps/ - Reservado TLV

    STR_HID_TITLE = 0x00BB, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_HID_BTN_TEST = 0x00BC, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_HID_TAB_KB = 0x00BD, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_HID_TAB_PAD = 0x00BE, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_HID_TAB_DECK = 0x00BF, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_HID_BTN_CLEAR = 0x00C0, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_HID_KB_PH = 0x00C1, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_HID_PAD_HINT = 0x00C2, // DEPRECATED: migrado a apps/ - Reservado TLV

    // Modos USB (Fase UsbModal)
    STR_CFG_USB_OPT_HID = 0x00C3,
    STR_CFG_USB_OPT_FIDO = 0x00C4,
    STR_CFG_USB_OPT_HOST = 0x00C5,
    STR_CFG_USB_SUB_FIDO = 0x00C6, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_USB_TO_FIDO = 0x00C7,

    // Modos USB (Fase 4 Modos Puros)
    STR_CFG_USB_OPT_CDC = 0x00C8,
    STR_CFG_USB_SUB_CDC = 0x00C9, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_CFG_USB_TO_CDC = 0x00CA,

    // Modo Bootloader
    STR_PWR_BTN_BOOTLOADER = 0x00CB, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_TOAST_BOOTLOADER = 0x00CC, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_BOOTLOADER_TITLE = 0x00CD, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_BOOTLOADER_DESC = 0x00CE, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_PWR_BOOTLOADER_HINT = 0x00CF, // DEPRECATED: migrado a apps/ - Reservado TLV

    // Subsistema de Seguridad y Bloqueo Core (0x00D0 - 0x00D9)
    STR_SEC_ENTER_PIN = 0x00D0,
    STR_SEC_PIN_INCORRECT = 0x00D1,
    STR_SEC_ACCESS_GRANTED = 0x00D2,
    STR_SEC_LOCKED = 0x00D3,
    STR_SEC_UNLOCK = 0x00D4, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_CHANGE_PIN = 0x00D5, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_NEW_PIN = 0x00D6, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_CONFIRM_PIN = 0x00D7, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_POLICY_TITLE = 0x00D8, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_POLICY_DESC = 0x00D9, // DEPRECATED: migrado a apps/ - Reservado TLV

    // Ajustes y Vista de Seguridad (0x00DA - 0x00E5)
    STR_SEC_POLICY_DISABLED = 0x00DA, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_POLICY_DISABLED_SUB = 0x00DB, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_POLICY_LOCKSCREEN = 0x00DC, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_POLICY_LOCKSCREEN_SUB = 0x00DD, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_POLICY_SETTINGS = 0x00DE, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_POLICY_SETTINGS_SUB = 0x00DF, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_CREDENTIALS_TITLE = 0x00E0, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_STATUS_DEFAULT_PIN = 0x00E1, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_STATUS_CUSTOM_PIN = 0x00E2, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_BTN_LOCK_NOW = 0x00E3, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_TOAST_PIN_SAVED = 0x00E4, // DEPRECATED: migrado a apps/ - Reservado TLV
    STR_SEC_TOAST_POL_SAVED = 0x00E5, // DEPRECATED: migrado a apps/ - Reservado TLV

    // Total Count
    STR_COUNT = 0x00E6,
};

// Texto en idioma actual. Fallback a ES si falta clave. Nunca nullptr.
const char* tr(StrId id);

// Idioma en memoria (default ES hasta initLanguage()).
Lang getLanguage();
const char* getLanguageCode();  // "es" | "en"

// Fija idioma en memoria + persiste NVS cbdos_sys/lang (si hay backend).
void setLanguage(Lang lang);
void setLanguageByCode(const char* code);  // "es"/"en", otro -> ES

// Lee NVS cbdos_sys/lang (default "es") y fija memoria. Llamar tras
// initPersistenceBackend() y antes de la UI. Sin backend -> queda ES.
void initLanguage();

// Hook Fase 2 (packs SD /sdcard/lang/*.tlv): stub con fallback a Flash.
bool loadSdPack(const char* path);

}  // namespace lang
}  // namespace cbdos
