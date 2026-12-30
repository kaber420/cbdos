#include "apps_registry.hpp"
#include "settings/app.hpp"
#include "system/lua_runner/app.hpp"
#include "system/cartridge/app.hpp"
#include "debug/lottie_test/app.hpp"
#include "debug/landscape_test/app.hpp"
#include "debug/kvm_client/app.hpp"
#include "main/files/app.hpp"
#include "main/editor/app.hpp"
#include "main/music/app.hpp"
#include "main/radio/app.hpp"
#include "main/gallery/app.hpp"
#include "main/recorder/app.hpp"
#include "main/utilities/app.hpp"
#include "main/tablehub/app.hpp"

namespace cbdos {
namespace apps {

void registerAllApps(cbdos::ui::AppRegistry& registry) {
    settings::registerApp(registry);
    lua_runner::registerApp(registry);
    cartridge::registerApp(registry);
    lottie_test::registerApp(registry);
    landscape_test::registerApp(registry);
    kvm_client::registerApp(registry);
    files::registerApp(registry);
    editor::registerApp(registry);
    music::registerApp(registry);
    radio::registerApp(registry);
    gallery::registerApp(registry);
    recorder::registerApp(registry);
    utilities::registerApp(registry);
    tablehub::registerApp(registry);
}

} // namespace apps
} // namespace cbdos
