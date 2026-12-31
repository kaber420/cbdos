#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos/camera.hpp"
#include "cbdos_build_profile.h"
#include "lang.hpp"

#if CBDOS_FEATURE_MULTIMEDIA
#include "CameraView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace camera {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if CBDOS_FEATURE_MULTIMEDIA
    if (!cbdos::camera::isHardwarePresent()) {
        return;
    }

    using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::CameraView;

    AppDescriptor desc;
    desc.id = "camera";
    desc.title = cbdos::apps::camera::lang::tr(cbdos::apps::camera::lang::Key::APP_CAMERA);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::LVGL_SYMBOL, "", LV_SYMBOL_VIDEO };
    desc.accentColor = 0x06B6D4;
    desc.visibleInDashboard = true;
    desc.manifest.permissions = { "camera", "storage" };
    desc.manifest.requiresHw = { "camera" };
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<CameraView>());
    };
    registry.registerApp(desc);
#else
    (void)registry;
#endif
}

} // namespace camera
} // namespace apps
} // namespace cbdos
