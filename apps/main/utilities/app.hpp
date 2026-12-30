#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "UtilitiesView.hpp"
#include "cbdos/language.hpp"

namespace cbdos {
namespace apps {
namespace utilities {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
    using cbdos::lang::tr;
    using cbdos::lang::StrId;
    using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::UtilitiesView;

    AppDescriptor desc;
    desc.id = "utilities";
    desc.title = tr(StrId::STR_APP_UTILITIES);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::SYSTEM_BUILTIN, "utilities", LV_SYMBOL_SETTINGS };
    desc.accentColor = 0x7209B7;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<UtilitiesView>());
    };
    registry.registerApp(desc);
}

} // namespace utilities
} // namespace apps
} // namespace cbdos
