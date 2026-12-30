#pragma once

#include "AppRegistry.hpp"
#include "assets/SystemIcons.hpp"
#include "icon.hpp"
#include "UIManager.hpp"
#include "ConfigView.hpp"
#include "pages/RadioConfigView.hpp"
#include "modals/LockPinModal.hpp"
#include "lang.hpp"
#include "cbdos/security.hpp"

namespace cbdos {
namespace apps {
namespace settings {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
            using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::LockPinModal;
    using cbdos::ui::ConfigView;
    using cbdos::ui::RadioConfigView;

    auto launchWithPolicy = [](std::function<void()> openView) {
        using cbdos::security::LockService;
        using cbdos::security::LockPolicy;
        if (LockService::getInstance().getPolicy() == LockPolicy::SettingsOnly) {
            LockPinModal::show(cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::SEC_ENTER_PIN), openView);
        } else {
            openView();
        }
    };

    AppDescriptor desc;
    desc.id = "config";
    desc.title = cbdos::apps::settings::lang::tr(cbdos::apps::settings::lang::Key::APP_CONFIG);
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::SYSTEM_BUILTIN, "config", LV_SYMBOL_SETTINGS };
    desc.accentColor = 0x9D4EDD;
    desc.visibleInDashboard = true;
    desc.launchAction = [launchWithPolicy]() {
        launchWithPolicy([]() {
            UIManager::getInstance().pushView(std::make_shared<ConfigView>());
        });
    };
    desc.launchWithArg = [launchWithPolicy](const std::string& arg) {
        launchWithPolicy([arg]() {
            if (arg == "radio") {
                UIManager::getInstance().pushView(std::make_shared<RadioConfigView>());
            } else {
                UIManager::getInstance().pushView(std::make_shared<ConfigView>());
            }
        });
    };
    cbdos::ui::SystemIcons::registerIcon("config", iconData());
    registry.registerApp(desc);
}

} // namespace settings
} // namespace apps
} // namespace cbdos
