#pragma once

#include "AppRegistry.hpp"
#include "assets/SystemIcons.hpp"
#include "icon.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"
#include "lang.hpp"

#if CBDOS_FEATURE_MULTIMEDIA
#include "RadioView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace radio {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_MULTIMEDIA
            using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::RadioView;

    AppDescriptor desc;
    desc.id = "radio";
    desc.title = cbdos::apps::radio::lang::tr(cbdos::apps::radio::lang::Key::APP_RADIO);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::SYSTEM_BUILTIN, "radio", LV_SYMBOL_AUDIO };
    desc.accentColor = 0x8B5CF6;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<RadioView>());
    };
    cbdos::ui::SystemIcons::registerIcon("radio", iconData());
    registry.registerApp(desc);
#else
    (void)registry;
#endif
}

} // namespace radio
} // namespace apps
} // namespace cbdos
