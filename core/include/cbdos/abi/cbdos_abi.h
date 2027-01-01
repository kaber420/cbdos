/*
 * cbdos_abi.h - ABI nativa de CBDos (C puro, versionada). FASE 1.
 *
 * Frontera entre el firmware host (Flash) y apps .cbx cargadas en PSRAM.
 * Reglas: solo C (sin STL/excepciones/RTTI), interfaces versionadas
 * {id, version, size}; nuevas funciones SOLO al final de cada struct.
 * Convencion de nombres: ver specs/architecture/especificacion_abi_cbdos_y_cargador_psram.md (1.1)
 */
#ifndef CBDOS_ABI_H
#define CBDOS_ABI_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- FourCC */
#define CBD_FOURCC(a, b, c, d) \
    ((uint32_t)(uint8_t)(a) | ((uint32_t)(uint8_t)(b) << 8) | \
     ((uint32_t)(uint8_t)(c) << 16) | ((uint32_t)(uint8_t)(d) << 24))

/* IDs de interfaz (neutros, sin prefijo de proyecto) */
#define CBD_SYS   CBD_FOURCC('S', 'Y', 'S', ' ')
#define CBD_MEM   CBD_FOURCC('M', 'E', 'M', ' ')
#define CBD_LOG   CBD_FOURCC('L', 'O', 'G', ' ')
#define CBD_RTOS  CBD_FOURCC('R', 'T', 'O', 'S')
/* Fase 2 */
#define CBD_FS    CBD_FOURCC('F', 'S', ' ', ' ')
#define CBD_DISP  CBD_FOURCC('D', 'I', 'S', 'P')
#define CBD_INPT  CBD_FOURCC('I', 'N', 'P', 'T')
/* Fase 3 */
#define CBD_UI    CBD_FOURCC('U', 'I', ' ', ' ')
/* Fase 4 */
#define CBD_AUDI  CBD_FOURCC('A', 'U', 'D', 'I')
/* Pendientes de definir: LVGL, RADI */
#define CBD_NET   CBD_FOURCC('N', 'E', 'T', ' ')
#define CBD_BLE   CBD_FOURCC('B', 'L', 'E', ' ')
#define CBD_USB   CBD_FOURCC('U', 'S', 'B', ' ')

/* ------------------------------------------------- Cabecera e import table */
typedef struct {
    uint32_t id;       /* CBD_SYS, CBD_MEM, ... */
    uint16_t version;  /* version provista por el firmware host */
    uint16_t size;     /* sizeof(struct) del proveedor */
} cbd_iface_hdr_t;

#define CBD_IMPORT_REQUIRED 0
#define CBD_IMPORT_OPTIONAL 1

typedef struct {
    uint32_t id;
    uint16_t min_version;
    uint8_t  flags;      /* CBD_IMPORT_REQUIRED / CBD_IMPORT_OPTIONAL */
    uint8_t  reserved;
    const cbd_iface_hdr_t* ptr; /* rellenado por el loader antes de main() */
} cbd_import_t;

/* ------------------------------------------------------------ Contenedor */
#define CBX_MAGIC          CBD_FOURCC('C', 'B', 'X', '1')
#define CBX_FORMAT_VERSION 1

typedef struct {
    uint32_t magic;            /* CBX_MAGIC */
    uint16_t format_version;   /* CBX_FORMAT_VERSION */
    uint16_t header_size;      /* sizeof(cbx_header_t) = 64 */
    uint32_t slow_size;        /* imagen codigo+rodata+data -> PSRAM */
    uint32_t bss_size;         /* a cero por el loader */
    uint32_t fast_size;        /* imagen opcional -> SRAM (0 = ninguna) */
    uint32_t reloc_offset;     /* offset de la tabla de relocalizaciones */
    uint32_t reloc_count;
    uint32_t entry_offset;     /* offset del entry dentro de la imagen SLOW */
    uint32_t manifest_offset;  /* offset de cbx_manifest_t en SLOW */
    uint32_t image_crc32;      /* CRC32 de slow+fast */
    uint32_t reloc_crc32;      /* CRC32 de la tabla de relocalizaciones */
    uint32_t flags;
    uint32_t fast_bss_size;    /* ceros tras la imagen FAST */
    uint32_t reserved[3];
} cbx_header_t;               /* 64 bytes */

#ifdef __cplusplus
static_assert(sizeof(cbx_header_t) == 64, "cbx_header_t debe medir 64 bytes");
#else
_Static_assert(sizeof(cbx_header_t) == 64, "cbx_header_t debe medir 64 bytes");
#endif

/*
 * Layout en archivo: [cbx_header_t][SLOW slow_size][FAST fast_size][relocs]
 * Todos los *_offset son desde el inicio de la imagen SLOW.
 * Relocalizaciones (semantica RISC-V, ver cbx_loader_core.cpp):
 *   site = region (bit 27: FAST) + offset (bits 0..26), tipo en bits 28..31.
 *   value = destino de enlace (S+A) como offset en su region (bit 31: FAST).
 */
typedef struct {
    uint32_t off_type;
    uint32_t value;
} cbx_reloc_t;

enum {
    CBX_R_ABS32        = 1,
    CBX_R_HI20         = 2,
    CBX_R_LO12_I       = 3,
    CBX_R_LO12_S       = 4,
    CBX_R_PCREL_HI20   = 5,  /* auipc que cruza SLOW <-> FAST */
    CBX_R_PCREL_LO12_I = 6,
    CBX_R_PCREL_LO12_S = 7,
    CBX_R_DIFF32       = 8   /* diferencia de etiquetas entre regiones */
};

#define CBX_RELOC_SITE_FAST (1u << 27)
#define CBX_RELOC_VAL_FAST  (1u << 31)
#define CBX_RELOC_OFF(r)    ((r)->off_type & 0x07FFFFFFu)
#define CBX_RELOC_TYPE(r)   ((r)->off_type >> 28)
#define CBX_FAST_LINK_BASE  0x10000000u   /* direccion de enlace de la region FAST */

#define CBX_PERM_NET     (1u << 0)
#define CBX_PERM_USB     (1u << 1)
#define CBX_PERM_STORAGE (1u << 2)
#define CBX_PERM_AUDIO   (1u << 3)
#define CBX_PERM_BLE     (1u << 4)
#define CBX_PERM_RADIO   (1u << 5)

typedef struct {
    char     name[32];
    char     app_id[32];
    char     author[32];
    uint32_t version;          /* semver empaquetado 0x00MMmmpp */
    uint32_t min_ram_psram;
    uint32_t permissions;      /* CBX_PERM_* */
    uint32_t import_count;
    uint32_t import_offset;    /* offset de cbd_import_t[] en SLOW */
    uint32_t reserved[4];
} cbx_manifest_t;

/* Entry point de la app: recibe la tabla de imports ya resuelta. */
typedef int (*cbx_entry_fn)(const cbd_import_t* imports, uint32_t count);

/* ------------------------------------------------------------------- SYS */
#define CBD_SYS_VERSION 1
typedef struct {
    cbd_iface_hdr_t hdr;
    uint32_t (*get_time_ms)(void);
    uint64_t (*get_time_us)(void);
    void     (*sleep_ms)(uint32_t ms);
    void     (*yield_task)(void);
    size_t   (*get_free_heap)(void);
    size_t   (*get_free_psram)(void);
    uint32_t (*get_os_version)(void);   /* semver empaquetado 0x00MMmmpp */
    /* NO se expone restart/bootloader: una app no reinicia el SO. */
} cbd_sys_t;

/* ------------------------------------------------------------------- MEM */
#define CBD_MEM_VERSION 1
typedef struct {
    cbd_iface_hdr_t hdr;
    void* (*alloc_psram)(size_t size);
    void* (*realloc_psram)(void* ptr, size_t size);
    void* (*alloc_dma)(size_t size);
    void* (*alloc_internal)(size_t size);
    void* (*realloc_internal)(void* ptr, size_t size);
    void  (*free_mem)(void* ptr);
    /* Todas rastreadas por app (ResourceTracker) y liberadas al salir. */
} cbd_mem_t;

/* ------------------------------------------------------------------- LOG */
#define CBD_LOG_VERSION 1
typedef enum {
    CBD_LOG_LEVEL_ERROR = 0,
    CBD_LOG_LEVEL_WARN,
    CBD_LOG_LEVEL_INFO,
    CBD_LOG_LEVEL_DEBUG,
    CBD_LOG_LEVEL_VERBOSE
} cbd_log_level_t;

typedef struct {
    cbd_iface_hdr_t hdr;
    /* El mensaje ya viene formateado (vsnprintf en el lado de la app). */
    void (*write)(cbd_log_level_t level, const char* tag, const char* msg);
} cbd_log_t;

/* ------------------------------------------------------------------ RTOS */
#define CBD_RTOS_VERSION 1
typedef void* cbd_task_handle_t;
typedef void* cbd_mutex_handle_t;
typedef void (*cbd_task_fn_t)(void* param);

typedef struct {
    cbd_iface_hdr_t hdr;
    cbd_task_handle_t  (*create_task)(cbd_task_fn_t fn, const char* name,
                                      uint32_t stack_size, void* param,
                                      uint32_t priority, int core_id);
    void               (*delete_task)(cbd_task_handle_t handle); /* NULL = actual */
    void               (*sleep_ms)(uint32_t ms);
    cbd_mutex_handle_t (*create_mutex)(void);
    bool               (*lock_mutex)(cbd_mutex_handle_t h, uint32_t timeout_ms);
    void               (*unlock_mutex)(cbd_mutex_handle_t h);
    void               (*delete_mutex)(cbd_mutex_handle_t h);
} cbd_rtos_t;

/* -------------------------------------------------------------------- FS */
#define CBD_FS_VERSION 1
typedef enum {
    CBD_STORAGE_INTERNAL_FLASH = 0,
    CBD_STORAGE_SD_CARD,
    CBD_STORAGE_USB_DRIVE
} cbd_storage_type_t;

typedef struct {
    const char* name;       /* valido solo durante el callback */
    uint64_t    size;
    bool        is_directory;
    bool        is_deleted;
    uint32_t    start_cluster;
} cbd_file_entry_t;

typedef struct {
    bool     is_mounted;
    uint64_t total_bytes;
    uint64_t used_bytes;
    uint64_t free_bytes;
    char     label[32];
} cbd_storage_stats_t;

typedef void (*cbd_list_dir_cb_t)(const cbd_file_entry_t* entry, void* ctx);

typedef struct {
    cbd_iface_hdr_t hdr;
    bool (*mount_sd)(void);
    bool (*unmount_sd)(void);
    bool (*is_sd_mounted)(void);
    bool (*is_flash_mounted)(void);
    bool (*get_stats)(cbd_storage_type_t type, cbd_storage_stats_t* out);
    bool (*file_exists)(const char* path);
    bool (*delete_file)(const char* path);
    bool (*copy_file)(const char* src, const char* dst);
    bool (*make_dir)(const char* path);
    /* Lee hasta buf_size bytes; devuelve bytes leidos o -1 si error. */
    int64_t (*read_file)(const char* path, void* buf, size_t buf_size);
    bool    (*write_file)(const char* path, const void* data, size_t len);
    bool    (*list_dir)(const char* path, bool include_deleted,
                        cbd_list_dir_cb_t cb, void* ctx);
    /* Stream I/O (hooks stdio). Handle 0 = invalido. Rastreado por app. */
    uint32_t (*open)(const char* path, const char* mode);
    int64_t  (*read)(uint32_t h, void* buf, size_t len);
    int64_t  (*write)(uint32_t h, const void* buf, size_t len);
    int64_t  (*seek)(uint32_t h, int64_t offset, int whence);
    void     (*close)(uint32_t h);
} cbd_fs_t;

/* ------------------------------------------------------------------ DISP */
#define CBD_DISP_VERSION 1
typedef struct {
    uint16_t width;
    uint16_t height;
    bool     has_hw_2d;
    uint8_t  target_fps;
    bool     is_touch_supported;
} cbd_display_caps_t;

typedef enum {
    CBD_ORIENT_PORTRAIT = 0,
    CBD_ORIENT_LANDSCAPE = 1,
    CBD_ORIENT_PORTRAIT_INVERTED = 2,
    CBD_ORIENT_LANDSCAPE_INVERTED = 3
} cbd_orientation_t;

typedef struct {
    cbd_iface_hdr_t hdr;
    void    (*get_capabilities)(cbd_display_caps_t* out);
    void    (*set_brightness)(uint8_t percent);
    uint8_t (*get_brightness)(void);
    void*   (*get_framebuffer)(int index);
    void    (*flush)(void);
    bool    (*lock)(uint32_t timeout_ms);
    void    (*unlock)(void);
    bool    (*set_orientation)(cbd_orientation_t o);
    cbd_orientation_t (*get_orientation)(void);
    bool    (*is_landscape)(void);
} cbd_disp_t;

/* ------------------------------------------------------------------ INPT */
#define CBD_INPT_VERSION 1
typedef struct {
    bool     is_pressed;
    uint16_t x;
    uint16_t y;
    uint8_t  finger_count;
} cbd_touch_point_t;

typedef struct {
    cbd_iface_hdr_t hdr;
    bool (*get_touch)(cbd_touch_point_t* out);
    bool (*has_physical_keyboard)(void);
} cbd_inpt_t;

/* -------------------------------------------------------------------- UI */
#define CBD_UI_VERSION 1
typedef struct {
    cbd_iface_hdr_t hdr;
    void (*show_notification)(const char* message, uint32_t duration_ms);
    void (*open_dashboard)(void);
    void (*toggle_quick_settings)(void);
    bool (*is_quick_settings_open)(void);
    /* Registro de vista raiz / ciclo de vida: por definir en Fase 3. */
} cbd_ui_t;

/* ------------------------------------------------------------------ AUDI */
#define CBD_AUDI_VERSION 1
typedef struct {
    uint32_t sample_rate;
    uint8_t  channels;
    uint8_t  bits_per_sample;
    uint8_t  mic_gain_db;
    uint8_t  reserved;
} cbd_record_config_t;

typedef struct {
    cbd_iface_hdr_t hdr;
    /* Sink (altavoz) */
    bool   (*sink_init)(uint32_t sample_rate, uint8_t channels, uint8_t bits);
    void   (*sink_deinit)(void);
    size_t (*sink_write)(const void* pcm, size_t size, uint32_t timeout_ms);
    void   (*set_volume)(uint8_t percent);
    uint8_t (*get_volume)(void);
    bool   (*set_sample_rate)(uint32_t hz);
    void   (*mute)(bool enable);
    void   (*play_tone)(uint32_t freq_hz, uint32_t duration_ms);
    /* Source (microfono): PERMISO sensible, con proxy + indicador en HeaderBar */
    bool   (*source_init)(const cbd_record_config_t* cfg);
    void   (*source_deinit)(void);
    size_t (*source_read)(void* dest, size_t size, uint32_t timeout_ms);
    void   (*set_mic_gain)(uint8_t gain_db);
    float  (*get_peak_level)(void);
} cbd_audi_t;

/* ------------------------------------------------------------------ NET */
#define CBD_NET_VERSION 1
typedef enum {
    CBD_NET_DISCONNECTED = 0,
    CBD_NET_CONNECTING,
    CBD_NET_CONNECTED,
    CBD_NET_ERROR
} cbd_net_status_t;

typedef struct {
    bool supported;
    bool enabled;
    bool link_up;
    cbd_net_status_t status;
    char ip[16];
    char subnet[16];
    char gateway[16];
    char dns[16];
    char mac[18];
} cbd_eth_info_t;

typedef enum {
    CBD_HTTP_GET = 0, CBD_HTTP_POST, CBD_HTTP_PUT,
    CBD_HTTP_DELETE, CBD_HTTP_PATCH, CBD_HTTP_HEAD
} cbd_http_method_t;

typedef struct {
    const char* key;
    const char* value;
} cbd_http_header_t;

typedef struct {
    cbd_http_method_t method;
    const char* url;
    const cbd_http_header_t* headers;   /* array, puede ser NULL */
    uint32_t header_count;
    const void* body;                   /* puede ser NULL */
    size_t body_len;
    uint32_t timeout_ms;
    size_t max_body_capture;            /* tope de bytes escritos en resp_buf */
    bool insecure;
    const char* ca_cert_pem;            /* opcional */
} cbd_http_request_t;

typedef struct {
    int  status_code;
    bool success;
    bool truncated;
    uint32_t rtt_ms;
    size_t body_len;                    /* bytes escritos en resp_buf */
    char error_message[64];
} cbd_http_response_t;

typedef struct {
    cbd_iface_hdr_t hdr;
    bool (*connect_wifi)(const char* ssid, const char* password);
    bool (*connect_wifi_static)(const char* ssid, const char* password,
                                const char* ip, const char* gateway,
                                const char* subnet, const char* dns);
    void (*disconnect_wifi)(void);
    cbd_net_status_t (*get_status)(void);
    bool (*is_connected)(void);
    bool (*get_ip_address)(char* buf, size_t len);
    int8_t (*get_rssi)(void);
    bool (*has_ethernet)(void);
    bool (*set_ethernet_enabled)(bool enable);
    bool (*get_ethernet_info)(cbd_eth_info_t* out);
    /* HTTP plano: el cuerpo de respuesta se copia a resp_buf (propiedad de la app). */
    bool (*http_execute)(const cbd_http_request_t* req, void* resp_buf,
                         size_t resp_buf_size, cbd_http_response_t* resp);
    /* Sockets planos. Handle 0 = invalido. Rastreados por app. */
    uint32_t (*sock_open)(bool tcp);
    bool     (*sock_connect)(uint32_t h, const char* host, uint16_t port, uint32_t timeout_ms);
    int32_t  (*sock_send)(uint32_t h, const void* data, size_t len);
    int32_t  (*sock_recv)(uint32_t h, void* buf, size_t len, uint32_t timeout_ms);
    void     (*sock_close)(uint32_t h);
} cbd_net_t;

/* ------------------------------------------------------------------ BLE */
#define CBD_BLE_VERSION 1
typedef enum {
    CBD_BLE_UNAVAILABLE = 0,
    CBD_BLE_OFF,
    CBD_BLE_IDLE,
    CBD_BLE_SCANNING,
    CBD_BLE_ADVERTISING
} cbd_ble_state_t;

typedef struct {
    cbd_iface_hdr_t hdr;
    bool            (*is_available)(void);
    cbd_ble_state_t (*get_state)(void);
    bool            (*init)(const char* device_name);
    bool            (*start_scan)(void);
    bool            (*stop_scan)(void);
    /* Resultados de escaneo, conexion GATT y advertising (BleLab/Strike):
     * por definir. Advertising y payloads ofensivos requeriran permiso RADIO. */
} cbd_ble_t;

/* ------------------------------------------------------------------- USB */
#define CBD_USB_VERSION 1
typedef enum {
    CBD_USB_MODE_HID = 0,
    CBD_USB_MODE_HOST = 1,
    CBD_USB_MODE_FIDO = 2,
    CBD_USB_MODE_CDC = 3
} cbd_usb_mode_t;

typedef struct {
    cbd_iface_hdr_t hdr;
    cbd_usb_mode_t (*get_boot_mode)(void);
    cbd_usb_mode_t (*get_pending_mode)(void);
    bool           (*needs_reboot)(void);
    /* Solo consulta. Cambiar modo / reiniciar NO se expone a apps. */
    /* Acceso HID/Host controlado: por definir. */
} cbd_usb_t;

#ifdef __cplusplus
}
#endif

#endif /* CBDOS_ABI_H */
