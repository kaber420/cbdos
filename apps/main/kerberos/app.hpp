#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "KerberosView.hpp"
#include "cbdos/language.hpp"

namespace cbdos {
namespace apps {
namespace kerberos {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
    using cbdos::lang::tr;
    using cbdos::lang::StrId;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::KerberosView;

    registry.registerApp({
        "kerberos",
        tr(StrId::STR_APP_KERBEROS),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_USB },
        0x10B981,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<KerberosView>()); }
    });
}

} // namespace kerberos
} // namespace apps
} // namespace cbdos
