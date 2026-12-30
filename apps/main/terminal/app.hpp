#pragma once

#include "AppRegistry.hpp"
#include "assets/SystemIcons.hpp"
#include "icon.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"

#if CBDOS_FEATURE_TERMINAL
#include "TerminalView.hpp"
#include "lang.hpp"
#endif

namespace cbdos {
namespace apps {
namespace terminal {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_TERMINAL
            using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::TerminalView;

    cbdos::ui::SystemIcons::registerIcon("terminal", iconData());
    registry.registerApp({
        "terminal",
        cbdos::apps::terminal::lang::tr(cbdos::apps::terminal::lang::Key::APP_TERMINAL),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "terminal", LV_SYMBOL_KEYBOARD },
        0x10B981,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<TerminalView>()); }
    });
#else
    (void)registry;
#endif
}

} // namespace terminal
} // namespace apps
} // namespace cbdos
