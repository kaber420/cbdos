#pragma once

#include "AppRegistry.hpp"
#include "assets/SystemIcons.hpp"
#include "icon.hpp"
#include "UIManager.hpp"
#include "UtilitiesView.hpp"
#include "lang.hpp"

namespace cbdos {
namespace apps {
namespace utilities {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
            using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::UtilitiesView;

    AppDescriptor desc;
    desc.id = "utilities";
    desc.title = cbdos::apps::utilities::lang::tr(cbdos::apps::utilities::lang::Key::APP_UTILITIES);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::SYSTEM_BUILTIN, "utilities", LV_SYMBOL_SETTINGS };
    desc.accentColor = 0x7209B7;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<UtilitiesView>());
    };
    cbdos::ui::SystemIcons::registerIcon("utilities", iconData());
    registry.registerApp(desc);
}

} // namespace utilities
} // namespace apps
} // namespace cbdos
