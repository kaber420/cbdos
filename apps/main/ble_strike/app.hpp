#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"

#if CBDOS_FEATURE_BLE_STRIKE
#include "BleStrikeView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace ble_strike {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_BLE_STRIKE
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::BleStrikeView;

    registry.registerApp({
        "ble_strike",
        "BLE Lab",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_BLUETOOTH },
        0xD90429,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<BleStrikeView>()); }
    });
#else
    (void)registry;
#endif
}

} // namespace ble_strike
} // namespace apps
} // namespace cbdos
