#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"

#if CBDOS_FEATURE_BLE_SHIELD
#include "BleShieldView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace ble_shield {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_BLE_SHIELD
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::BleShieldView;

    registry.registerApp({
        "ble_shield",
        "BLE Shield",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_BLUETOOTH },
        0x0077B6,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<BleShieldView>()); }
    });
#else
    (void)registry;
#endif
}

} // namespace ble_shield
} // namespace apps
} // namespace cbdos
