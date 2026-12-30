#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"

#if CBDOS_FEATURE_REST_PROBER
#include "RestProberView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace rest_prober {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_REST_PROBER
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::RestProberView;

    cbdos::ui::AppDescriptor desc;
    desc.id = "restprober";
    desc.title = "RestProber";
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::LVGL_SYMBOL, "", LV_SYMBOL_PLAY };
    desc.accentColor = 0x00F5D4;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<RestProberView>());
    };
    desc.launchWithArg = [](const std::string& url) {
        UIManager::getInstance().pushView(std::make_shared<RestProberView>(url));
    };
    registry.registerApp(desc);
#else
    (void)registry;
#endif
}

} // namespace rest_prober
} // namespace apps
} // namespace cbdos
