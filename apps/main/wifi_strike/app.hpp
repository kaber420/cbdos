#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"

#if CBDOS_FEATURE_WIFI_STRIKE
#include "WifiStrikeView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace wifi_strike {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_WIFI_STRIKE
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::WifiStrikeView;

    registry.registerApp({
        "wifi_strike",
        "Wi-Fi Strike",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_WARNING },
        0xE63946,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<WifiStrikeView>()); }
    });
#else
    (void)registry;
#endif
}

} // namespace wifi_strike
} // namespace apps
} // namespace cbdos
