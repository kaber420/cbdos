#pragma once

#include "AppRegistry.hpp"
#include "assets/SystemIcons.hpp"
#include "icon.hpp"
#include "UIManager.hpp"
#include "LuaRunnerView.hpp"
#include "LuappView.hpp"
#include "lang.hpp"

namespace cbdos {
namespace apps {
namespace lua_runner {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
            using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::LuaRunnerView;
    using cbdos::ui::LuappView;

    registry.setLuappLauncher([](const std::string& filePath,
                                 const std::string& title,
                                 const std::string& iconSymbol) {
        UIManager::getInstance().pushView(
            std::make_shared<LuappView>(filePath, title, iconSymbol)
        );
    });

    AppDescriptor desc;
    desc.id = "lua";
    desc.title = cbdos::apps::lua_runner::lang::tr(cbdos::apps::lua_runner::lang::Key::APP_LUA);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::SYSTEM_BUILTIN, "lua", LV_SYMBOL_EDIT };
    desc.accentColor = 0x4361EE;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<LuaRunnerView>());
    };
    desc.launchWithArg = [](const std::string& path) {
        UIManager::getInstance().pushView(std::make_shared<LuaRunnerView>(path));
    };
    desc.handledExtensions = { ".lua" };
    cbdos::ui::SystemIcons::registerIcon("lua", iconData());
    registry.registerApp(desc);
}

} // namespace lua_runner
} // namespace apps
} // namespace cbdos
