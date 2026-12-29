#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos/language.hpp"
#include "cbdos/security.hpp"
#include "cbdos_build_profile.h"
#include "modals/LockPinModal.hpp"

// Vistas del sistema
#include "views/ConfigView.hpp"
#include "views/LuaRunnerView.hpp"
#include "views/editor/TextEditorView.hpp"
#include "views/files/FileManagerView.hpp"
#include "views/HidView.hpp"
#include "views/DeckView.hpp"
#include "views/UtilitiesView.hpp"
#include "views/TlvBrowserView.hpp"
#include "views/LuappView.hpp"
#include "views/MeshCoreView.hpp"
#include "views/LandscapeTestView.hpp"
#if defined(CONFIG_CBDOS_ENABLE_KVM)
#include "../kvm/KvmClientView.hpp"
#endif
#include "../apps/kerberos/KerberosView.hpp"
#include "../lua/LuappManager.hpp"

#if CBDOS_FEATURE_MULTIMEDIA
#include "views/music/MusicPlayerView.hpp"
#include "views/AudioRecorderView.hpp"
#include "views/GalleryListView.hpp"
#include "views/RadioView.hpp"
#include "views/LottieTestView.hpp"
#endif

#if CBDOS_FEATURE_FLASHER
#include "views/FlasherView.hpp"
#endif
#if CBDOS_FEATURE_CARTRIDGE
#include "views/CartridgeView.hpp"
#endif
#if CBDOS_FEATURE_TERMINAL
#include "views/TerminalView.hpp"
#endif
#if CBDOS_FEATURE_LAN_RECON
#include "views/LanReconView.hpp"
#endif
#if CBDOS_FEATURE_REST_PROBER
#include "views/RestProberView.hpp"
#endif
#include "views/omniwisp/OmniwispView.hpp"
#if CBDOS_FEATURE_SDR
#include "views/SdrView.hpp"
#endif

#if CBDOS_FEATURE_WIFI_SHIELD
#include "views/WifiShieldView.hpp"
#endif
#if CBDOS_FEATURE_BLE_SHIELD
#include "views/BleShieldView.hpp"
#endif
#if CBDOS_FEATURE_WIFI_STRIKE
#include "views/WifiStrikeView.hpp"
#endif
#if CBDOS_FEATURE_BLE_STRIKE
#include "views/BleStrikeView.hpp"
#endif

#include <algorithm>

namespace cbdos {
namespace ui {

AppRegistry& AppRegistry::getInstance() {
    static AppRegistry instance;
    return instance;
}

void AppRegistry::initSystemApps() {
    if (m_initialized) return;
    m_initialized = true;

    using cbdos::lang::tr;
    using cbdos::lang::StrId;

    // 1. TlvBrowser
    registerApp({
        "browser",
        tr(StrId::STR_APP_BROWSER),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "browser", LV_SYMBOL_DIRECTORY },
        0x00E5FF,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<TlvBrowserView>()); }
    });

#if CBDOS_FEATURE_MULTIMEDIA
    // 2. Galería
    registerApp({
        "gallery",
        tr(StrId::STR_APP_GALLERY),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "gallery", LV_SYMBOL_IMAGE },
        0xF72585,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<GalleryListView>()); }
    });
#endif

    // 3. Administrador de Archivos
    registerApp({
        "files",
        tr(StrId::STR_APP_FILES),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "files", LV_SYMBOL_FILE },
        0xFFB703,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<FileManagerView>()); }
    });

    // 4. Utilidades
    registerApp({
        "utilities",
        tr(StrId::STR_APP_UTILITIES),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "utilities", LV_SYMBOL_SETTINGS },
        0x7209B7,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<UtilitiesView>()); }
    });

#if CBDOS_FEATURE_CARTRIDGE
    // 5. Motor de Cartuchos
    registerApp({
        "cartridge",
        tr(StrId::STR_APP_CARTRIDGE),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "cartridge", LV_SYMBOL_PLAY },
        0x4CC9F0,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<CartridgeView>()); }
    });
#endif

    // 6. Lua Runner
    registerApp({
        "lua",
        tr(StrId::STR_APP_LUA),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "lua", LV_SYMBOL_EDIT },
        0x4361EE,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<LuaRunnerView>()); }
    });

    // 7. Editor de Texto
    registerApp({
        "editor",
        tr(StrId::STR_APP_EDITOR),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "editor", LV_SYMBOL_EDIT },
        0x3B82F6,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<TextEditorView>()); }
    });

#if CBDOS_FEATURE_MULTIMEDIA
    // 8. Radio Web
    registerApp({
        "radio",
        tr(StrId::STR_APP_RADIO),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "radio", LV_SYMBOL_AUDIO },
        0x8B5CF6,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<RadioView>()); }
    });
#endif

#if CBDOS_FEATURE_FLASHER
    // 9. Flasheador USB
    registerApp({
        "flasher",
        tr(StrId::STR_APP_FLASHER),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "flasher", LV_SYMBOL_DOWNLOAD },
        0xF59E0B,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<FlasherView>()); }
    });
#endif

#if CBDOS_FEATURE_TERMINAL
    // 10. Terminal Serie / SSH
    registerApp({
        "terminal",
        tr(StrId::STR_APP_TERMINAL),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "terminal", LV_SYMBOL_KEYBOARD },
        0x10B981,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<TerminalView>()); }
    });
#endif

    // 11. USB HID / BadUSB
    registerApp({
        "hid",
        tr(StrId::STR_APP_HID),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_KEYBOARD },
        0xFFD60A,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<HidView>()); }
    });

    // 11b. Deck / MacroPad
    registerApp({
        "deck",
        "Deck",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_PLAY },
        0x3B82F6,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<DeckView>()); }
    });

    // 12. MeshCore Companion
    registerApp({
        "meshcore",
        tr(StrId::STR_APP_MESHCORE),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_WIFI },
        0x00E5FF,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<MeshCoreView>()); }
    });

#if CBDOS_FEATURE_LAN_RECON
    // 13. Reconocimiento LAN
    registerApp({
        "recon",
        "LAN Recon",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_WIFI },
        0x00F5D4,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<LanReconView>()); }
    });
#endif

#if CBDOS_FEATURE_REST_PROBER
    // 13c. RestProber (Cliente HTTP / REST API)
    registerApp({
        "restprober",
        "RestProber",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_PLAY },
        0x00F5D4,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<RestProberView>()); }
    });
#endif

    // 13d. OmniWISP Suite (AirOS & MikroTik Tool)
    registerApp({
        "omniwisp",
        "OmniWISP",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_WIFI },
        0x00F5D4,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<OmniwispView>()); }
    });

#if CBDOS_FEATURE_SDR
    // 13b. SDR Spectrum Analyzer (ESPARGOS Companion)
    registerApp({
        "sdr",
        "SDR Spectrum",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_WIFI },
        0x37C964,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<SdrView>()); }
    });
#endif

#if CBDOS_FEATURE_MULTIMEDIA
    // 14. Grabadora de Audio
    registerApp({
        "recorder",
        tr(StrId::STR_APP_RECORDER),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "recorder", LV_SYMBOL_AUDIO },
        0xEF4444,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<AudioRecorderView>()); }
    });

    // 15. Reproductor de Música
    registerApp({
        "music",
        tr(StrId::STR_APP_MUSIC),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "music", LV_SYMBOL_AUDIO },
        0x00E5FF,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<MusicPlayerView>()); }
    });
#endif

    // 16. Kerberos Vault
    registerApp({
        "kerberos",
        tr(StrId::STR_APP_KERBEROS),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_USB },
        0x10B981,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<KerberosView>()); }
    });

#if CBDOS_FEATURE_MULTIMEDIA
    // 17. Animaciones Lottie
    registerApp({
        "lottie",
        tr(StrId::STR_APP_LOTTIE),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_IMAGE },
        0x06D6A0,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<LottieTestView>()); }
    });
#endif

#if CBDOS_FEATURE_WIFI_SHIELD
    // 18. Wi-Fi Shield
    registerApp({
        "wifi_shield",
        "Wi-Fi Shield",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_WIFI },
        0x00B4D8,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<WifiShieldView>()); }
    });
#endif

#if CBDOS_FEATURE_BLE_SHIELD
    // 19. BLE Shield
    registerApp({
        "ble_shield",
        "BLE Shield",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_BLUETOOTH },
        0x0077B6,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<BleShieldView>()); }
    });
#endif

#if CBDOS_FEATURE_WIFI_STRIKE
    // 20. Wi-Fi Strike
    registerApp({
        "wifi_strike",
        "Wi-Fi Strike",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_WARNING },
        0xE63946,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<WifiStrikeView>()); }
    });
#endif

#if CBDOS_FEATURE_BLE_STRIKE
    // 21. BLE Lab (emisor)
    registerApp({
        "ble_strike",
        "BLE Lab",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_BLUETOOTH },
        0xD90429,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<BleStrikeView>()); }
    });
#endif

    // 18. Configuración del Sistema
    registerApp({
        "config",
        tr(StrId::STR_APP_CONFIG),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "config", LV_SYMBOL_SETTINGS },
        0x9D4EDD,
        true,
        []() {
            using cbdos::security::LockService;
            using cbdos::security::LockPolicy;
            if (LockService::getInstance().getPolicy() == LockPolicy::SettingsOnly) {
                LockPinModal::show(
                    tr(StrId::STR_SEC_ENTER_PIN),
                    []() {
                        UIManager::getInstance().pushView(std::make_shared<ConfigView>());
                    }
                );
            } else {
                UIManager::getInstance().pushView(std::make_shared<ConfigView>());
            }
        }
    });

    // Demo de Pantalla Panorámica / Horizontal
    registerApp({
        "landscape_test",
        "Panoramica",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_IMAGE },
        0x10B981, // Verde Esmeralda
        true,
        []() {
            UIManager::getInstance().pushView(std::make_shared<LandscapeTestView>());
        }
    });

#if defined(CONFIG_CBDOS_ENABLE_KVM)
    // Cliente KVM Panorámico (Hardware P4)
    registerApp({
        "kvm_client",
        "KVM Remote",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_KEYBOARD },
        0x0284C7, // Azul Cielo Táctico
        true,
        []() {
            UIManager::getInstance().pushView(std::make_shared<KvmClientView>());
        }
    });
#endif
}

void AppRegistry::registerApp(const AppDescriptor& app) {
    auto it = std::find_if(m_apps.begin(), m_apps.end(), [&app](const AppDescriptor& existing) {
        return existing.id == app.id;
    });

    if (it != m_apps.end()) {
        *it = app;
    } else {
        m_apps.push_back(app);
    }
}

void AppRegistry::unregisterApp(const std::string& id) {
    m_apps.erase(
        std::remove_if(m_apps.begin(), m_apps.end(), [&id](const AppDescriptor& app) {
            return app.id == id;
        }),
        m_apps.end()
    );
}

const AppDescriptor* AppRegistry::findApp(const std::string& id) const {
    auto it = std::find_if(m_apps.begin(), m_apps.end(), [&id](const AppDescriptor& app) {
        return app.id == id;
    });
    if (it != m_apps.end()) {
        return &(*it);
    }
    return nullptr;
}

void AppRegistry::rescanExternalApps() {
    // 1. Eliminar apps dinámicas previas
    m_apps.erase(
        std::remove_if(m_apps.begin(), m_apps.end(), [](const AppDescriptor& app) {
            return app.origin == AppOrigin::LUA_SCRIPT;
        }),
        m_apps.end()
    );

    // 2. Escanear /sdcard/apps con LuappManager
    auto& luappMgr = cbdos::lua::LuappManager::getInstance();
    luappMgr.scanApps("/sdcard/apps");

    for (const auto& luaApp : luappMgr.getDiscoveredApps()) {
        AppDescriptor desc;
        desc.id = "luapp_" + luaApp.name;
        desc.title = luaApp.name;
        desc.origin = AppOrigin::LUA_SCRIPT;
        desc.accentColor = luaApp.accentColor;
        desc.visibleInDashboard = true;

        // Por ahora símbolo LVGL, en Fase 3/4 añadiremos soporte de icono FS
        desc.icon = { IconType::LVGL_SYMBOL, "", luaApp.iconSymbol };

        std::string filePath = luaApp.filePath;
        std::string title = luaApp.name;
        std::string iconSymbol = luaApp.iconSymbol;
        desc.launchAction = [filePath, title, iconSymbol]() {
            UIManager::getInstance().pushView(std::make_shared<LuappView>(filePath, title, iconSymbol));
        };

        registerApp(desc);
    }
}

void AppRegistry::clear() {
    m_apps.clear();
    m_initialized = false;
}

} // namespace ui
} // namespace cbdos
