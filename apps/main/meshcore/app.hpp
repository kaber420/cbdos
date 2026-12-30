#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "MeshCoreView.hpp"
#include "lang.hpp"

namespace cbdos {
namespace apps {
namespace meshcore {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
            using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::MeshCoreView;

    registry.registerApp({
        "meshcore",
        cbdos::apps::meshcore::lang::tr(cbdos::apps::meshcore::lang::Key::APP_MESHCORE),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_WIFI },
        0x00E5FF,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<MeshCoreView>()); }
    });
}

} // namespace meshcore
} // namespace apps
} // namespace cbdos
