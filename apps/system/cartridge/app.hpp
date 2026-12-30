#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"
#include "cbdos/language.hpp"

#if CBDOS_FEATURE_CARTRIDGE
#include "CartridgeView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace cartridge {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_CARTRIDGE
    using cbdos::lang::tr;
    using cbdos::lang::StrId;
    using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::CartridgeView;

    AppDescriptor desc;
    desc.id = "cartridge";
    desc.title = tr(StrId::STR_APP_CARTRIDGE);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::SYSTEM_BUILTIN, "cartridge", LV_SYMBOL_PLAY };
    desc.accentColor = 0x4CC9F0;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<CartridgeView>());
    };
    desc.handledExtensions = { ".wad", ".gbc", ".gb" };
    registry.registerApp(desc);
#else
    (void)registry;
#endif
}

} // namespace cartridge
} // namespace apps
} // namespace cbdos
