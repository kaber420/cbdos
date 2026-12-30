#pragma once

#include "AppRegistry.hpp"
#include "assets/SystemIcons.hpp"
#include "icon.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"
#include "lang.hpp"

#if CBDOS_FEATURE_MULTIMEDIA
#include "MusicPlayerView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace music {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_MULTIMEDIA
            using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::MusicPlayerView;

    AppDescriptor desc;
    desc.id = "music";
    desc.title = cbdos::music::lang::tr(cbdos::music::lang::Str::APP_TITLE);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::SYSTEM_BUILTIN, "music", LV_SYMBOL_AUDIO };
    desc.accentColor = 0x00E5FF;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<MusicPlayerView>());
    };
    desc.handledExtensions = { ".mp3", ".wav", ".aac" };
    cbdos::ui::SystemIcons::registerIcon("music", iconData());
    registry.registerApp(desc);
#else
    (void)registry;
#endif
}

} // namespace music
} // namespace apps
} // namespace cbdos
