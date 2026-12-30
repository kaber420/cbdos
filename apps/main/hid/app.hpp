#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "HidView.hpp"
#include "cbdos/language.hpp"

namespace cbdos {
namespace apps {
namespace hid {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
    using cbdos::lang::tr;
    using cbdos::lang::StrId;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::HidView;

    registry.registerApp({
        "hid",
        tr(StrId::STR_APP_HID),
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_KEYBOARD },
        0xFFD60A,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<HidView>()); }
    });
}

} // namespace hid
} // namespace apps
} // namespace cbdos
