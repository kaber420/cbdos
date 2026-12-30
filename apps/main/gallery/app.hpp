#pragma once

#include "AppRegistry.hpp"
#include "assets/SystemIcons.hpp"
#include "icon.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"
#include "lang.hpp"

#if CBDOS_FEATURE_MULTIMEDIA
#include "GalleryListView.hpp"
#include "GalleryView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace gallery {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_MULTIMEDIA
            using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::GalleryListView;
    using cbdos::ui::GalleryView;

    AppDescriptor desc;
    desc.id = "gallery";
    desc.title = cbdos::apps::gallery::lang::tr(cbdos::apps::gallery::lang::Key::APP_GALLERY);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::SYSTEM_BUILTIN, "gallery", LV_SYMBOL_IMAGE };
    desc.accentColor = 0xF72585;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<GalleryListView>());
    };
    desc.launchWithArg = [](const std::string& path) {
        size_t slash = path.rfind('/');
        std::string name = (slash != std::string::npos && slash + 1 < path.size())
            ? path.substr(slash + 1)
            : path;
        UIManager::getInstance().pushView(std::make_shared<GalleryView>(path, name));
    };
    desc.handledExtensions = { ".jpg", ".jpeg", ".png", ".bmp", ".gif", ".bin", ".raw" };
    cbdos::ui::SystemIcons::registerIcon("gallery", iconData());
    registry.registerApp(desc);
#else
    (void)registry;
#endif
}

} // namespace gallery
} // namespace apps
} // namespace cbdos
