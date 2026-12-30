#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"
#include "cbdos/language.hpp"

#if CBDOS_FEATURE_MULTIMEDIA
#include "LottieTestView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace lottie_test {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_MULTIMEDIA
    using cbdos::lang::tr;
    using cbdos::lang::StrId;
    using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::LottieTestView;

    AppDescriptor desc;
    desc.id = "lottie";
    desc.title = tr(StrId::STR_APP_LOTTIE);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::LVGL_SYMBOL, "", LV_SYMBOL_IMAGE };
    desc.accentColor = 0x06D6A0;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<LottieTestView>());
    };
    registry.registerApp(desc);
#else
    (void)registry;
#endif
}

} // namespace lottie_test
} // namespace apps
} // namespace cbdos
