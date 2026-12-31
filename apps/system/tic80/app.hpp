#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "Tic80View.hpp"

namespace cbdos {
namespace apps {
namespace tic80 {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
    using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::Tic80View;

    AppDescriptor desc;
    desc.id = "tic80";
    desc.title = "TIC-80";
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::SYSTEM_BUILTIN, "", LV_SYMBOL_PLAY };
    desc.accentColor = 0x38B764;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<Tic80View>());
    };
    desc.launchWithArg = [](const std::string& path) {
        UIManager::getInstance().pushView(std::make_shared<Tic80View>(path));
    };
    desc.handledExtensions = { ".tic" };
    registry.registerApp(desc);
}

} // namespace tic80
} // namespace apps
} // namespace cbdos
