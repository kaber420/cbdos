#pragma once

#include "AppRegistry.hpp"
#include "assets/SystemIcons.hpp"
#include "icon.hpp"
#include "UIManager.hpp"
#include "FileManagerView.hpp"
#include "lang.hpp"

namespace cbdos {
namespace apps {
namespace files {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
            using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::FileManagerView;

    AppDescriptor desc;
    desc.id = "files";
    desc.title = cbdos::files::lang::tr(cbdos::files::lang::Str::APP_TITLE);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::SYSTEM_BUILTIN, "files", LV_SYMBOL_FILE };
    desc.accentColor = 0xFFB703;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<FileManagerView>());
    };
    cbdos::ui::SystemIcons::registerIcon("files", iconData());
    registry.registerApp(desc);
}

} // namespace files
} // namespace apps
} // namespace cbdos
