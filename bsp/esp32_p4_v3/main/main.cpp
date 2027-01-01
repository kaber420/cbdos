#include "cbdos/system.hpp"
#include "cbdos/board_identity.hpp"
#include "cbdos/display.hpp"
#include "cbdos/input.hpp"
#include "cbdos/storage.hpp"
#include "cbdos/audio.hpp"
#include "cbdos/network.hpp"
#include "cbdos/radio.hpp"
#include "cbdos/flasher.hpp"
#include "cbdos/uart.hpp"
#include "cbdos/ui.hpp"
#include "AppRegistry.hpp"
#include "apps_registry.hpp"
#include "cbdos/usb_manager.hpp"
#include "cbdos/mesh/mesh_engine.hpp"
#include "LVGL_Port.h"
#include "TouchHAL.h"
#include "RtcHAL.hpp"
#include "cbdos/config_manager.hpp"
#include "cbdos/language.hpp"
#include "cbdos/security.hpp"
#include "cbdos/time.hpp"
#include "cbdos/tts.hpp"
#include "cbdos/build_profile.hpp"
#if CBDOS_FEATURE_PICOTTS
#include "PicoTTSService.hpp"
#endif
#include <esp_log.h>
#include <nvs_flash.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace cbdos { namespace bsp { void registerScreenEncoder(); } }
namespace cbdos {
namespace bsp {
    void initPersistenceBackend();
    void initStorageBackend();
    void initAudioBackendP4();
    void initCameraBackendP4();
    void initHwJpegDecoderP4();
    void initUartBackendP4();
    void initGpioBackendP4();
    void initMeshTransportP4();
    void initHttpClientP4();
    void initSocketBackendP4();
    void initSshBackendP4();
    void initHidDriverP4();
    void initNetworkAdapterP4();
    void init_lan_recon_p4();
    void initNeighborDiscoveryP4();
    void initRadioBackendP4();
    void initWifiStrikeP4();
    void initUsbHostBackendP4();
    void initSystemConsoleP4();
    cbdos::time::ITimeProvider* getEspIdfTimeProvider();
}
}

static const char* TAG = "CBDos_Main";

extern "C" void app_main(void) {

    // Identidad v1 para el flasheador web: banner parseable por WebSerial.
    // Formato estable: CBDOS:BOARD=<board_id> SOC=<soc> VER=<version>
    // + responder "CBDOS:VERSION?" si algún día se cablea el RX CDC al CLI.
    cbdos::system::log(cbdos::system::LogLevel::Info, TAG,
                       "CBDOS:BOARD=%s SOC=%s SILICON=%s VER=%s",
                       cbdos::board::BOARD_ID, cbdos::board::SOC_TYPE, cbdos::board::SILICON_REV,
                       cbdos::board_identity::version());
    cbdos::system::log(cbdos::system::LogLevel::Info, TAG, "=== Iniciando CyBerDeck OS (CBDos v%s) ===", cbdos::board_identity::version());
    cbdos::system::log(cbdos::system::LogLevel::Info, TAG, "Soporte Flasheador Coprocesador C6: %s", 
                       cbdos::flasher::isSupported() ? "HABILITADO" : "DESHABILITADO");

    // 0. Inicializar NVS Flash para persistencia de configuraciones
    esp_err_t nvsRet = nvs_flash_init();
    if (nvsRet == ESP_ERR_NVS_NO_FREE_PAGES || nvsRet == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvsRet = nvs_flash_init();
    }
    if (nvsRet != ESP_OK) {
        cbdos::system::log(cbdos::system::LogLevel::Error, TAG, "Error inicializando NVS Flash: %s", esp_err_to_name(nvsRet));
    }

    // Inyectar el backend de persistencia NVS, Almacenamiento, Audio, UART, GPIO, Radio, Red, Sockets, Transporte de Malla, Cliente HTTP y USB HID
    cbdos::bsp::initPersistenceBackend();
    cbdos::bsp::initStorageBackend();
    cbdos::bsp::initAudioBackendP4();
    cbdos::bsp::initCameraBackendP4();
    cbdos::bsp::initUartBackendP4();
    cbdos::bsp::initGpioBackendP4();
    cbdos::bsp::initNetworkAdapterP4();
    cbdos::bsp::initSocketBackendP4();
    cbdos::bsp::initSshBackendP4();
    cbdos::bsp::initRadioBackendP4();
    // Stub de Wi-Fi Strike: el P4 no tiene radio integrada, pero registrarlo
    // permite a la UI consultar la disponibilidad sin comprobar nullptr.
    cbdos::bsp::initWifiStrikeP4();
    cbdos::bsp::initMeshTransportP4();
    cbdos::bsp::initHttpClientP4();
    cbdos::bsp::init_lan_recon_p4();
    cbdos::bsp::initNeighborDiscoveryP4();
    cbdos::bsp::initSystemConsoleP4();
    // Gestor USB de sistema: el único PHY HS es exclusivo por arranque.
    // Decide qué stack es dueño del hardware; las apps solo piden modo vía UsbManager.
    cbdos::usb::UsbManager::getInstance().init();
    if (cbdos::usb::UsbManager::getInstance().getBootMode() ==
        cbdos::usb::UsbMode::Host) {
        cbdos::bsp::initUsbHostBackendP4();
    } else {
        cbdos::bsp::initHidDriverP4();
        cbdos::system::log(cbdos::system::LogLevel::Info, TAG,
                           "USB modo HID: stack Host no iniciado (PHY libre para TinyUSB)");
    }

#if CBDOS_FEATURE_PICOTTS
    // Registrar servicio de TTS (Offline-First: permanece en reposo hasta su primer uso)
    cbdos::tts::setTTSService(&cbdos::tts::PicoTTSService::getInstance());
#endif

    // Inicializar radio determinista segun NVS (Offline-First)
    cbdos::radio::init();

    // Conectar time <--> mesh mediante callbacks (sin acoplamiento directo entre módulos)
    cbdos::time::setTowerSyncRequestCallback([]() {
        cbdos::mesh::MeshEngine::getInstance().sendTowerProbe();
    });
    cbdos::mesh::MeshEngine::getInstance().setEpochReceivedCallback([](time_t epoch) {
        cbdos::time::setEpoch(epoch, cbdos::time::TimeSource::Tower);
    });

    // Cargar configuraciones del sistema desde NVS
    SystemConfig sysCfg;
    ConfigManager::getInstance().loadSystem(sysCfg);
    cbdos::lang::initLanguage();  // Fase 1 i18n: aplica NVS cbdos_sys/lang antes de la UI
    cbdos::security::LockService::getInstance().init();  // Inicializar seguridad y cargar política NVS
    cbdos::system::log(cbdos::system::LogLevel::Info, TAG, "Preferencias NVS: Brillo=%d%%, Vol=%d%%, Auto-WiFi=%s, TZ Offset=%ld", 
                       sysCfg.brightness, sysCfg.volume, sysCfg.autoConnectWifi ? "SI" : "NO", (long)sysCfg.gmtOffsetSeconds);

    // Inicializar Servicio de Hora NTP con zona horaria persistida
    TimeConfig timeCfg;
    ConfigManager::getInstance().loadTime(timeCfg);
    cbdos::bsp::registerScreenEncoder();
    cbdos::time::init(cbdos::bsp::getEspIdfTimeProvider());
    cbdos::time::setNtpServer(timeCfg.ntpServer.c_str());
    cbdos::time::setTimezone(timeCfg.gmtOffsetSeconds, timeCfg.daylightOffsetSeconds);
    cbdos::time::setNtpEnabled(timeCfg.enabled);

    // 1. Inicializar Subsistema de Almacenamiento (MicroSD / Flash)
    if (!cbdos::storage::init()) {
        cbdos::system::log(cbdos::system::LogLevel::Warn, TAG, "Aviso: MicroSD no insertada o no montada al inicio");
    }

    // 2. Inicializar Subsistema de Pantalla a través de la API
    if (!cbdos::display::init()) {
        cbdos::system::log(cbdos::system::LogLevel::Error, TAG, "Error inicializando Display");
        return;
    }
    // Aplicar brillo configurado
    cbdos::display::setBrightness(sysCfg.brightness);
    
    // 3. Inicializar Entrada Táctil a través de la API
    if (!cbdos::input::init()) {
        cbdos::system::log(cbdos::system::LogLevel::Warn, TAG, "Aviso: Touch no detectado o fallo inicializacion");
    }

    // 3b. Inicializar RTC externo (RX8025T) sobre bus I2C compartido y restaurar hora UTC
    if (cbdos::bsp::RtcHAL::getInstance().init(TouchHAL::getInstance().getI2cBusHandle())) {
        if (cbdos::time::syncFromRtc()) {
            char rtcBuf[32];
            cbdos::time::getFormattedDate(rtcBuf, sizeof(rtcBuf), "%Y-%m-%d %H:%M:%S");
            cbdos::system::log(cbdos::system::LogLevel::Info, TAG, "Hora restaurada desde RTC externo: %s", rtcBuf);
        } else {
            cbdos::system::log(cbdos::system::LogLevel::Warn, TAG, "RTC detectado pero sin hora valida (VLF activo o pendiente de sync)");
        }
    }

    // 4. Inicializar Subsistema de Audio (I2S + Códec ES8311)
    if (!cbdos::audio::init()) {
        cbdos::system::log(cbdos::system::LogLevel::Warn, TAG, "Aviso: Fallo al inicializar subsistema de audio");
    }
    // Aplicar volumen configurado
    cbdos::audio::setVolume(sysCfg.volume);
    
    // 5. Inicializar Puerto LVGL 9.5
    if (LVGL_Port::getInstance().init() != ESP_OK) {
        cbdos::system::log(cbdos::system::LogLevel::Error, TAG, "Error inicializando LVGL 9.5 Port");
        return;
    }

    // 6. Inicializar Sistema de Interfaz Gráfica Universal
    if (LVGL_Port::getInstance().lock()) {
        cbdos::bsp::initHwJpegDecoderP4();
        cbdos::ui::AppRegistry::getInstance().addAppProvider(cbdos::apps::registerAllApps);
        if (!cbdos::ui::init()) {
            cbdos::system::log(cbdos::system::LogLevel::Error, TAG, "Error inicializando UI Core");
            LVGL_Port::getInstance().unlock();
            return;
        }
        LVGL_Port::getInstance().unlock();
    }

    // 7. Autoconexión Ethernet / Wi-Fi según NVS (Offline-First si están apagados)
    EthernetConfig ethCfg;
    ConfigManager::getInstance().loadEthernet(ethCfg);
    if (cbdos::network::hasEthernet() && ethCfg.enabled) {
        if (ethCfg.useStaticIp && !ethCfg.staticIp.empty()) {
            cbdos::network::configureEthernetStatic(
                ethCfg.staticIp.c_str(),
                ethCfg.gateway.c_str(),
                ethCfg.subnet.empty() ? "255.255.255.0" : ethCfg.subnet.c_str(),
                ethCfg.dns1.c_str()
            );
        } else {
            cbdos::network::configureEthernetDhcp();
        }
        cbdos::network::setEthernetEnabled(true);
    }

    if (sysCfg.autoConnectWifi) {
        xTaskCreatePinnedToCore([](void*) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            WiFiConfig wifiCfg;
            if (ConfigManager::getInstance().loadWiFi(wifiCfg) && wifiCfg.ssid.length() > 0) {
                cbdos::system::log(cbdos::system::LogLevel::Info, "AutoWiFi", "Iniciando conexion automatica a '%s'...", wifiCfg.ssid.c_str());
                if (wifiCfg.useStaticIp) {
                    cbdos::network::connectWifiStatic(
                        wifiCfg.ssid.c_str(),
                        wifiCfg.password.c_str(),
                        wifiCfg.staticIp.c_str(),
                        wifiCfg.gateway.c_str(),
                        wifiCfg.subnet.length() > 0 ? wifiCfg.subnet.c_str() : "255.255.255.0",
                        wifiCfg.dns1.c_str()
                    );
                } else {
                    cbdos::network::connectWifi(wifiCfg.ssid.c_str(), wifiCfg.password.c_str());
                }
            }
            vTaskDelete(nullptr);
        }, "auto_wifi_task", 4096, nullptr, 1, nullptr, 0);
    }

    auto caps = cbdos::display::getCapabilities();
    cbdos::system::log(cbdos::system::LogLevel::Info, TAG, "CyBerDeck OS v%s iniciado y operando a %d FPS en %dx%d!", 
                       cbdos::board_identity::version(), caps.targetFps, caps.width, caps.height);
}



