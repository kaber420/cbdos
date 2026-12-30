#pragma once

#include "AppRegistry.hpp"
#include "assets/SystemIcons.hpp"
#include "icon.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"
#include "lang.hpp"

#if CBDOS_FEATURE_MULTIMEDIA
#include "AudioRecorderView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace recorder {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_MULTIMEDIA
            using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::AudioRecorderView;

    AppDescriptor desc;
    desc.id = "recorder";
    desc.title = cbdos::apps::recorder::lang::tr(cbdos::apps::recorder::lang::Key::APP_RECORDER);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::SYSTEM_BUILTIN, "recorder", LV_SYMBOL_AUDIO };
    desc.accentColor = 0xEF4444;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<AudioRecorderView>());
    };
    cbdos::ui::SystemIcons::registerIcon("recorder", iconData());
    registry.registerApp(desc);
#else
    (void)registry;
#endif
}

} // namespace recorder
} // namespace apps
} // namespace cbdos
