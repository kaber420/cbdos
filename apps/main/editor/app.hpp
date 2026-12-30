#pragma once

#include "AppRegistry.hpp"
#include "assets/SystemIcons.hpp"
#include "icon.hpp"
#include "UIManager.hpp"
#include "TextEditorView.hpp"
#include "lang.hpp"

namespace cbdos {
namespace apps {
namespace editor {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
            using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::TextEditorView;

    AppDescriptor desc;
    desc.id = "editor";
    desc.title = cbdos::editor::lang::tr(cbdos::editor::lang::Str::APP_TITLE);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::SYSTEM_BUILTIN, "editor", LV_SYMBOL_EDIT };
    desc.accentColor = 0x3B82F6;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<TextEditorView>());
    };
    desc.launchWithArg = [](const std::string& path) {
        UIManager::getInstance().pushView(std::make_shared<TextEditorView>(path));
    };
    desc.handledExtensions = { ".txt", ".json", ".ini", ".enc", ".log", ".csv", ".md", ".c", ".h", ".cpp" };
    cbdos::ui::SystemIcons::registerIcon("editor", iconData());
    registry.registerApp(desc);
}

} // namespace editor
} // namespace apps
} // namespace cbdos
