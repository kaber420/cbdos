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
#include "main/browser/app.hpp"
#include "main/flasher/app.hpp"
#include "main/terminal/app.hpp"
#include "main/hid/app.hpp"
#include "main/deck/app.hpp"
#include "main/meshcore/app.hpp"
#include "main/lan_recon/app.hpp"
#include "main/rest_prober/app.hpp"
#include "main/omniwisp/app.hpp"
#include "main/sdr/app.hpp"
#include "main/kerberos/app.hpp"
#include "main/wifi_shield/app.hpp"
#include "main/ble_shield/app.hpp"
#include "main/wifi_strike/app.hpp"
#include "main/ble_strike/app.hpp"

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
    browser::registerApp(registry);
    flasher::registerApp(registry);
    terminal::registerApp(registry);
    hid::registerApp(registry);
    deck::registerApp(registry);
    meshcore::registerApp(registry);
    lan_recon::registerApp(registry);
    rest_prober::registerApp(registry);
    omniwisp::registerApp(registry);
    sdr::registerApp(registry);
    kerberos::registerApp(registry);
    wifi_shield::registerApp(registry);
    ble_shield::registerApp(registry);
    wifi_strike::registerApp(registry);
    ble_strike::registerApp(registry);
}

} // namespace apps
} // namespace cbdos
