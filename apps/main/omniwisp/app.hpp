#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"

#if !defined(CONFIG_CBDOS_PRODUCT_TABLEHUB)
#include "OmniwispView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace omniwisp {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if !defined(CONFIG_CBDOS_PRODUCT_TABLEHUB)
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::OmniwispView;

    registry.registerApp({
        "omniwisp",
        "OmniWISP",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_WIFI },
        0x00F5D4,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<OmniwispView>()); }
    });
#else
    (void)registry;
#endif
}

} // namespace omniwisp
} // namespace apps
} // namespace cbdos
