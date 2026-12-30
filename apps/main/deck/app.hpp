#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "DeckView.hpp"

namespace cbdos {
namespace apps {
namespace deck {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::DeckView;

    registry.registerApp({
        "deck",
        "Deck",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_PLAY },
        0x3B82F6,
        true,
        []() { UIManager::getInstance().pushView(std::make_shared<DeckView>()); }
    });
}

} // namespace deck
} // namespace apps
} // namespace cbdos
