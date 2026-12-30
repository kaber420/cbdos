#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"

#if CBDOS_FEATURE_FLASHER
#include "FlasherView.hpp"
#include "cbdos/language.hpp"
#endif

namespace cbdos {
namespace apps {
namespace flasher {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_FLASHER
    using cbdos::lang::tr;
    using cbdos::lang::StrId;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::FlasherView;

    registry.registerApp({
        "flasher",
        tr(StrId::STR_APP_FLASHER),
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
