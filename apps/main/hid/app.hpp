#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "HidView.hpp"
#include "lang.hpp"

namespace cbdos {
namespace apps {
namespace hid {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
            using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::HidView;

    registry.registerApp({
        "hid",
        cbdos::apps::hid::lang::tr(cbdos::apps::hid::lang::Key::APP_HID),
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
