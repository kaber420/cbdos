#pragma once

#include "AppRegistry.hpp"
#include "assets/SystemIcons.hpp"
#include "icon.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"

#if CBDOS_FEATURE_FLASHER
#include "FlasherView.hpp"
#include "lang.hpp"
#endif

namespace cbdos {
namespace apps {
namespace flasher {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_FLASHER
            using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::FlasherView;

    cbdos::ui::SystemIcons::registerIcon("flasher", iconData());
    registry.registerApp({
        "flasher",
        cbdos::apps::flasher::lang::tr(cbdos::apps::flasher::lang::Key::APP_FLASHER),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "flasher", LV_SYMBOL_DOWNLOAD },
        0xF59E0B,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<FlasherView>()); }
    });
#else
    (void)registry;
#endif
}

} // namespace flasher
} // namespace apps
} // namespace cbdos
