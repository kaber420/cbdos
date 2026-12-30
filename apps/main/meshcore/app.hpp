#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "MeshCoreView.hpp"
#include "cbdos/language.hpp"

namespace cbdos {
namespace apps {
namespace meshcore {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
    using cbdos::lang::tr;
    using cbdos::lang::StrId;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::MeshCoreView;

    registry.registerApp({
        "meshcore",
        tr(StrId::STR_APP_MESHCORE),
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
