#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "TlvBrowserView.hpp"
#include "cbdos/language.hpp"

namespace cbdos {
namespace apps {
namespace browser {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
    using cbdos::lang::tr;
    using cbdos::lang::StrId;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::TlvBrowserView;

    registry.registerApp({
        "browser",
        tr(StrId::STR_APP_BROWSER),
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
