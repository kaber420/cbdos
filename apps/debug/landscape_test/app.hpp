#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "LandscapeTestView.hpp"

namespace cbdos {
namespace apps {
namespace landscape_test {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
    using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::LandscapeTestView;

    AppDescriptor desc;
    desc.id = "landscape_test";
    desc.title = "Panoramica";
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::LVGL_SYMBOL, "", LV_SYMBOL_IMAGE };
    desc.accentColor = 0x10B981;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<LandscapeTestView>());
    };
    registry.registerApp(desc);
}

} // namespace landscape_test
} // namespace apps
} // namespace cbdos
