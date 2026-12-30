#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"

#if CBDOS_FEATURE_LAN_RECON
#include "LanReconView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace lan_recon {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_LAN_RECON
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::LanReconView;

    registry.registerApp({
        "recon",
        "LAN Recon",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_WIFI },
        0x00F5D4,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<LanReconView>()); }
    });
#else
    (void)registry;
#endif
}

} // namespace lan_recon
} // namespace apps
} // namespace cbdos
