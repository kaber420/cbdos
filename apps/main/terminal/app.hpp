#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"

#if CBDOS_FEATURE_TERMINAL
#include "TerminalView.hpp"
#include "cbdos/language.hpp"
#endif

namespace cbdos {
namespace apps {
namespace terminal {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_TERMINAL
    using cbdos::lang::tr;
    using cbdos::lang::StrId;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::TerminalView;

    registry.registerApp({
        "terminal",
        tr(StrId::STR_APP_TERMINAL),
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
