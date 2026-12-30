#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "FileManagerView.hpp"
#include "cbdos/language.hpp"

namespace cbdos {
namespace apps {
namespace files {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
    using cbdos::lang::tr;
    using cbdos::lang::StrId;
    using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::FileManagerView;

    AppDescriptor desc;
    desc.id = "files";
    desc.title = tr(StrId::STR_APP_FILES);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::SYSTEM_BUILTIN, "files", LV_SYMBOL_FILE };
    desc.accentColor = 0xFFB703;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<FileManagerView>());
    };
    registry.registerApp(desc);
}

} // namespace files
} // namespace apps
} // namespace cbdos
