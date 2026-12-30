#pragma once

#include "AppRegistry.hpp"
#include "UIManager.hpp"
#include "cbdos_build_profile.h"

#if defined(CONFIG_CBDOS_PRODUCT_TABLEHUB) || CBDOS_DEFAULT_VIEW == CBDOS_VIEW_TABLEHUB_KDS || CBDOS_DEFAULT_VIEW == CBDOS_VIEW_TABLEHUB_TABLETOP
#include "TableHubKdsView.hpp"
#include "TableHubTabletopView.hpp"
#endif

namespace cbdos {
namespace apps {
namespace tablehub {

inline void registerApp(cbdos::ui::AppRegistry& registry) {
#if defined(CONFIG_CBDOS_PRODUCT_TABLEHUB) || CBDOS_DEFAULT_VIEW == CBDOS_VIEW_TABLEHUB_KDS || CBDOS_DEFAULT_VIEW == CBDOS_VIEW_TABLEHUB_TABLETOP
    using cbdos::ui::AppDescriptor;
    using cbdos::ui::AppOrigin;
    using cbdos::ui::IconType;
    using cbdos::ui::UIManager;
    using cbdos::ui::TableHubKdsView;
    using cbdos::ui::TableHubTabletopView;

    registry.registerApp({
        "tablehub_kds",
        "TableHub KDS",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_LIST },
        0xF59E0B,
        false,
        []() { UIManager::getInstance().switchView(std::make_shared<TableHubKdsView>()); }
    });

    registry.registerApp({
        "tablehub_tabletop",
        "TableHub Tabletop",
        AppOrigin::SYSTEM_NATIVE,
        { IconType::LVGL_SYMBOL, "", LV_SYMBOL_HOME },
        0x10B981,
        false,
        []() { UIManager::getInstance().switchView(std::make_shared<TableHubTabletopView>()); }
    });
#else
    (void)registry;
#endif
}

} // namespace tablehub
} // namespace apps
} // namespace cbdos
