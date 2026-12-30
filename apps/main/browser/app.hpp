#pragma once

#include "AppRegistry.hpp"
#include "assets/SystemIcons.hpp"
#include "icon.hpp"
#include "UIManager.hpp"
#include "TlvBrowserView.hpp"
#include "lang.hpp"

namespace cbdos {
namespace apps {
namespace browser {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
            using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::TlvBrowserView;

    cbdos::ui::SystemIcons::registerIcon("browser", iconData());
    registry.registerApp({
        "browser",
        cbdos::apps::browser::lang::tr(cbdos::apps::browser::lang::Key::APP_BROWSER),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::SYSTEM_BUILTIN, "browser", LV_SYMBOL_DIRECTORY },
        0x00E5FF,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<TlvBrowserView>()); }
    });
}

} // namespace browser
} // namespace apps
} // namespace cbdos
