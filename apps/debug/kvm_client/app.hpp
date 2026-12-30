#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"

#if defined(CONFIG_CBDOS_ENABLE_KVM)
#include "KvmClientView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace kvm_client {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if defined(CONFIG_CBDOS_ENABLE_KVM)
    using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::KvmClientView;

    AppDescriptor desc;
    desc.id = "kvm_client";
    desc.title = "KVM Remote";
    desc.origin = AppOrigin::SYSTEM_NATIVE;
    desc.icon = { IconType::LVGL_SYMBOL, "", LV_SYMBOL_KEYBOARD };
    desc.accentColor = 0x0284C7;
    desc.visibleInDashboard = true;
    desc.launchAction = []() {
        UIManager::getInstance().pushView(std::make_shared<KvmClientView>());
    };
    registry.registerApp(desc);
#else
    (void)registry;
#endif
}

} // namespace kvm_client
} // namespace apps
} // namespace cbdos
