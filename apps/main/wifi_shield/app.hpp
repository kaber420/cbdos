#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"

#if CBDOS_FEATURE_WIFI_SHIELD
#include "WifiShieldView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace wifi_shield {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_WIFI_SHIELD
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::WifiShieldView;

    registry.registerApp({
        "wifi_shield",
        "Wi-Fi Shield",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_WIFI },
        0x00B4D8,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<WifiShieldView>()); }
    });
#else
    (void)registry;
#endif
}

} // namespace wifi_shield
} // namespace apps
} // namespace cbdos
