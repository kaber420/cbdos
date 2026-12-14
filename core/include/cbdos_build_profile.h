#pragma once

#if defined(__has_include)
    #if __has_include(<sdkconfig.h>)
        #include <sdkconfig.h>
    #endif
#endif

// ============================================================================
// CBDos Build Profiles & Modular Feature Flags
// Especificación: specs/architecture/plan_perfiles_compilacion_productos_cbdos_y_tablehub.md
// ============================================================================

// Identificadores de Vista Inicial
#define CBDOS_VIEW_DASHBOARD            1
#define CBDOS_VIEW_TABLEHUB_KDS         2
#define CBDOS_VIEW_TABLEHUB_TABLETOP    3

// Políticas de Barra del Sistema por defecto (HeaderLayoutPolicy)
#define CBDOS_HEADER_LAYOUT_AUTO            0
#define CBDOS_HEADER_LAYOUT_TOPBAR          1
#define CBDOS_HEADER_LAYOUT_SIDEBAR_DOCKED  2
#define CBDOS_HEADER_LAYOUT_SIDEBAR_OVERLAY 3

#if defined(CONFIG_CBDOS_PRODUCT_TABLEHUB)
    // ------------------------------------------------------------------------
    // FAMILIA: TABLEHUB (Hostelería y Restauración)
    // ------------------------------------------------------------------------
    #define CBDOS_PRODUCT_NAME          "TableHub"
    #define CBDOS_FEATURE_DASHBOARD     0
    #define CBDOS_FEATURE_KIOSK_LOCK    1
    #define CBDOS_FEATURE_STAFF_PIN     1
    #define CBDOS_FEATURE_TERMINAL      0
    #define CBDOS_FEATURE_FLASHER       0
    #define CBDOS_FEATURE_LAN_RECON     0
    #define CBDOS_FEATURE_CARTRIDGE     0
    #define CBDOS_FEATURE_PICOTTS       0
    #define CBDOS_FEATURE_HELIX_CODECS  0
    #define CBDOS_FEATURE_LUA           1
    #define CBDOS_FEATURE_TABLEHUB_MQTT 1
    #define CBDOS_FEATURE_SDR           0
    #define CBDOS_FEATURE_REST_PROBER   0
    #define CBDOS_FEATURE_MULTIMEDIA    0

    #if defined(CONFIG_TABLEHUB_MODE_KDS)
        #define CBDOS_PROFILE_NAME      "TableHub KDS"
        #define CBDOS_FEATURE_KDS_ALERT 1
        #define CBDOS_DEFAULT_VIEW      CBDOS_VIEW_TABLEHUB_KDS
        #ifndef CBDOS_DEFAULT_HEADER_LAYOUT
            #define CBDOS_DEFAULT_HEADER_LAYOUT CBDOS_HEADER_LAYOUT_SIDEBAR_OVERLAY
        #endif
    #elif defined(CONFIG_TABLEHUB_MODE_TABLETOP)
        #define CBDOS_PROFILE_NAME      "TableHub Tabletop"
        #define CBDOS_FEATURE_KDS_ALERT 0
        #define CBDOS_DEFAULT_VIEW      CBDOS_VIEW_TABLEHUB_TABLETOP
        #ifndef CBDOS_DEFAULT_HEADER_LAYOUT
            #define CBDOS_DEFAULT_HEADER_LAYOUT CBDOS_HEADER_LAYOUT_SIDEBAR_OVERLAY
        #endif
    #else
        #error "Debe especificar un modo de TableHub: CONFIG_TABLEHUB_MODE_KDS o CONFIG_TABLEHUB_MODE_TABLETOP"
    #endif

#else
    // ------------------------------------------------------------------------
    // FAMILIA: CYBERDECK (Default)
    // ------------------------------------------------------------------------
    #define CBDOS_PRODUCT_NAME          "CBDos Cyberdeck"
    #define CBDOS_FEATURE_DASHBOARD     1
    #define CBDOS_FEATURE_KIOSK_LOCK    0
    #define CBDOS_FEATURE_STAFF_PIN     0
    #define CBDOS_FEATURE_TABLEHUB_MQTT 0
    #define CBDOS_FEATURE_KDS_ALERT     0
    #define CBDOS_DEFAULT_VIEW          CBDOS_VIEW_DASHBOARD
    #ifndef CBDOS_DEFAULT_HEADER_LAYOUT
        #define CBDOS_DEFAULT_HEADER_LAYOUT CBDOS_HEADER_LAYOUT_AUTO
    #endif

    #if defined(CONFIG_CBDOS_PROFILE_LITE)
        #define CBDOS_PROFILE_NAME      "Cyberdeck Lite"
        #define CBDOS_FEATURE_MULTIMEDIA 0
        #define CBDOS_FEATURE_TERMINAL  1
        #define CBDOS_FEATURE_FLASHER   0
        #define CBDOS_FEATURE_LAN_RECON 0
        #define CBDOS_FEATURE_CARTRIDGE 0
        #define CBDOS_FEATURE_PICOTTS   0
        #define CBDOS_FEATURE_HELIX_CODECS 0
        #define CBDOS_FEATURE_LUA       0
        #define CBDOS_FEATURE_SDR       0
        #define CBDOS_FEATURE_REST_PROBER 0
        #define CBDOS_FEATURE_WIFI_SHIELD 0
        #define CBDOS_FEATURE_BLE_SHIELD  0
        #define CBDOS_FEATURE_WIFI_STRIKE 0
        #define CBDOS_FEATURE_BLE_STRIKE  0

    #elif defined(CONFIG_CBDOS_PROFILE_RED)
        #define CBDOS_PROFILE_NAME      "Cyberdeck Red"
        #define CBDOS_THEME_DEFAULT_ACCENT 0xE63946
        #define CBDOS_FEATURE_MULTIMEDIA 0
        #define CBDOS_FEATURE_TERMINAL  1
        #define CBDOS_FEATURE_FLASHER   1
        #define CBDOS_FEATURE_LAN_RECON 1
        #define CBDOS_FEATURE_REST_PROBER 1
        #define CBDOS_FEATURE_CARTRIDGE 0
        #define CBDOS_FEATURE_PICOTTS   0
        #define CBDOS_FEATURE_HELIX_CODECS 0
        #define CBDOS_FEATURE_LUA       1
        #define CBDOS_FEATURE_SDR       1
        #define CBDOS_FEATURE_WIFI_SHIELD 1
        #define CBDOS_FEATURE_BLE_SHIELD  1
        #define CBDOS_FEATURE_WIFI_STRIKE 1
        #define CBDOS_FEATURE_BLE_STRIKE  1

    #else
        #ifndef CONFIG_CBDOS_PROFILE_FULL
            #define CONFIG_CBDOS_PROFILE_FULL 1
        #endif
        #define CBDOS_PROFILE_NAME      "Cyberdeck Full"
        #define CBDOS_FEATURE_MULTIMEDIA 1
        #define CBDOS_FEATURE_TERMINAL  1
        #define CBDOS_FEATURE_FLASHER   1
        #define CBDOS_FEATURE_LAN_RECON 1
        #define CBDOS_FEATURE_REST_PROBER 1
        #define CBDOS_FEATURE_CARTRIDGE 1
        #define CBDOS_FEATURE_PICOTTS   1
        #define CBDOS_FEATURE_HELIX_CODECS 1
        #define CBDOS_FEATURE_LUA       1

        #if defined(CONFIG_CBDOS_FEATURE_SDR) || defined(CBDOS_ENABLE_SDR)
            #define CBDOS_FEATURE_SDR   1
        #else
            #define CBDOS_FEATURE_SDR   0
        #endif
        #define CBDOS_FEATURE_WIFI_SHIELD 1
        #define CBDOS_FEATURE_BLE_SHIELD  1
        #define CBDOS_FEATURE_WIFI_STRIKE 1
        #define CBDOS_FEATURE_BLE_STRIKE  1
    #endif

#endif
