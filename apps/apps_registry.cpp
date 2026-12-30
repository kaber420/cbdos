#include "apps_registry.hpp"
#include "settings/app.hpp"
#include "system/lua_runner/app.hpp"
#include "system/cartridge/app.hpp"
#include "debug/lottie_test/app.hpp"
#include "debug/landscape_test/app.hpp"
#include "debug/kvm_client/app.hpp"

namespace cbdos {
namespace apps {

void registerAllApps(cbdos::ui::AppRegistry& registry) {
    settings::registerApp(registry);
    lua_runner::registerApp(registry);
    cartridge::registerApp(registry);
    lottie_test::registerApp(registry);
    landscape_test::registerApp(registry);
    kvm_client::registerApp(registry);
}

} // namespace apps
} // namespace cbdos
