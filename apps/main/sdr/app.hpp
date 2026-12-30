#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"

#if CBDOS_FEATURE_SDR
#include "SdrView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace sdr {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_SDR
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::SdrView;

    registry.registerApp({
        "sdr",
        "SDR Spectrum",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_WIFI },
        0x37C964,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<SdrView>()); }
    });
#else
    (void)registry;
#endif
}

} // namespace sdr
} // namespace apps
} // namespace cbdos
