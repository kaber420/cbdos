#include "AppRegistry.hpp"
#include "LuappManager.hpp"

#include <algorithm>
#include <cctype>

namespace cbdos {
namespace ui {

AppRegistry& AppRegistry::getInstance() {
    static AppRegistry instance;
    return instance;
}

void AppRegistry::initSystemApps() {
    if (m_initialized) return;
    m_initialized = true;

    // Invocar proveedores externos registrados (ej. componente apps/)
    for (auto& provider : m_providers) {
        if (provider) {
            provider(*this);
        }
    }
}

void AppRegistry::addAppProvider(AppProvider provider) {
    if (!provider) return;
    m_providers.push_back(std::move(provider));
    if (m_initialized) {
        m_providers.back()(*this);
    }
}

void AppRegistry::setLuappLauncher(LuappLauncher launcher) {
    m_luappLauncher = std::move(launcher);
}

void AppRegistry::setViewLauncher(ViewLauncher launcher) {
    m_viewLauncher = std::move(launcher);
}

bool AppRegistry::open(const std::string& id, const std::string& arg) {
    initSystemApps();
    const AppDescriptor* app = findApp(id);
    if (!app) return false;
    // Si hay launcher de vistas registrado, delegar para soportar instancias en segundo plano
    if (m_viewLauncher) {
        m_viewLauncher(id, arg);
        return true;
    }
    if (!arg.empty() && app->launchWithArg) {
        app->launchWithArg(arg);
        return true;
    }
    if (app->launchAction) {
        app->launchAction();
        return true;
    }
    return false;
}

bool AppRegistry::openFile(const std::string& filePath) {
    initSystemApps();
    size_t dotPos = filePath.rfind('.');
    if (dotPos == std::string::npos || dotPos == filePath.size() - 1) return false;

    std::string ext = filePath.substr(dotPos);
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    for (const auto& app : m_apps) {
        for (const auto& handled : app.handledExtensions) {
            std::string h = handled;
            std::transform(h.begin(), h.end(), h.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (h == ext) {
                return open(app.id, filePath);
            }
        }
    }
    return false;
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
            auto& launcher = AppRegistry::getInstance().m_luappLauncher;
            if (launcher) {
                launcher(filePath, title, iconSymbol);
            }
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
