file(GLOB_RECURSE HELIX_SRCS 
    "lib/libhelix/src/libhelix-mp3/*.c" 
    "lib/libhelix/src/libhelix-aac/*.c"
    "lib/libhelix/src/utils/*.cpp"
    "lib/libhelix/src/utils/*.c"
)

file(GLOB_RECURSE LUA_SRCS
    "lib/liblua/*.c"
    "src/services/lua/bindings/*.cpp"
)

set(TIC80_SRCS
    "lib/tic80/src/core/core.c"
    "lib/tic80/src/core/draw.c"
    "lib/tic80/src/core/io.c"
    "lib/tic80/src/core/sound.c"
    "lib/tic80/src/tic.c"
    "lib/tic80/src/cart.c"
    "lib/tic80/src/tools.c"
    "lib/tic80/src/fontmap.c"
    "lib/tic80/src/tilesheet.c"
    "lib/tic80/src/script.c"
    "lib/tic80/src/api/lua.c"
    "lib/tic80/src/api/luaapi.c"
    "lib/tic80/src/api/parse_note.c"
    "src/services/tic80/Tic80Runtime.cpp"
)

file(GLOB_RECURSE PICOTTS_SRCS
    "lib/picotts/lib/*.c"
    "lib/picotts/*.c"
)
list(FILTER PICOTTS_SRCS EXCLUDE REGEX ".*/picorsrc\\.c$")

set(CORE_SRCS 
    "src/cbdos_core.cpp"
    "src/ui/ThemeEngine.cpp"
    "src/ui/UIManager.cpp"
    "src/ui/AppRegistry.cpp"
    "src/ui/desktop/ShellLayoutManager.cpp"
    "src/ui/desktop/WallpaperManager.cpp"
    "src/ui/themes/DefaultTheme.cpp"
    "src/ui/assets/SystemIcons.cpp"
    "src/ui/components/HeaderBar.cpp"
    "src/ui/components/QuickSettingsPanel.cpp"
    "src/ui/components/AnimatedWallpaper.cpp"
    "src/ui/components/wallpapers/ConstellationEffect.cpp"
    "src/ui/components/wallpapers/WavesEffect.cpp"
    "src/ui/components/wallpapers/ComicDriveEffect.cpp"
    "src/ui/components/wallpapers/FirefliesEffect.cpp"
    "src/ui/components/wallpapers/TouchSwarmEffect.cpp"
    "src/ui/components/wallpapers/Synthwave80sEffect.cpp"
    "src/ui/components/wallpapers/MatrixRainEffect.cpp"
    "src/ui/mascot/RobotMascotWidget.cpp"
    "src/ui/desktop/DashboardView.cpp"
    "src/ui/desktop/AppDrawerView.cpp"
    "src/services/mesh/meshcore/meshcore_client.cpp"
    "src/services/mesh/meshcore/meshcore_store.cpp"
    "src/ui/modals/AboutModal.cpp"
    "src/ui/modals/LanguageModal.cpp"
    "src/ui/modals/UsbModal.cpp"
    "src/ui/modals/KerberosPromptModal.cpp"
    "src/ui/modals/PermissionPromptModal.cpp"
    "src/ui/modals/SystemModalCoordinator.cpp"
    "src/ui/modals/StaffPinModal.cpp"
    "src/ui/modals/LockPinModal.cpp"
    "src/services/audio/AudioPlayer.cpp"
    "src/services/audio/Id3Metadata.cpp"
    "src/services/audio/WavRecorder.cpp"
    "src/services/audio/RadioManager.cpp"
    "src/services/mesh/tlv/mesh_header.cpp"
    "src/services/mesh/tlv/tlv_dictionary.cpp"
    "src/services/mesh/tlv/tlv_parser.cpp"
    "src/services/mesh/MeshEngine.cpp"
    "src/system/storage.cpp"
    "src/system/urm.cpp"
    "src/system/audio.cpp"
    "src/system/uart.cpp"
    "src/system/gpio.cpp"
    "src/system/serial.cpp"
    "src/system/ConfigManager.cpp"
    "src/system/NotificationCenter.cpp"
    "src/system/PermissionManager.cpp"
    "src/system/CameraBroker.cpp"
    "src/system/language.cpp"
    "src/system/PowerManager.cpp"
    "src/system/ServiceManager.cpp"
    "src/system/SystemMonitor.cpp"
    "src/system/usb_manager.cpp"
    "src/system/usb_host.cpp"
    "src/system/system_cli.cpp"
    "src/system/shell_parser.cpp"
    "src/system/shell_engine.cpp"
    "src/system/ScreenCaptureService.cpp"
    "src/ui/components/CaptureFab.cpp"
    "src/services/network/http_client.cpp"
    "src/services/network/network.cpp"
    "src/services/network/radio.cpp"
    "src/services/network/socket.cpp"
    "src/services/network/ssh_client.cpp"
    "src/services/network/network_interface.cpp"
    "src/services/network/lan_recon.cpp"
    "src/services/network/OuiDatabase.cpp"
    "src/services/ble/BleCompanyDatabase.cpp"
    "src/services/network/LanScannerService.cpp"
    "src/services/network/RestProberService.cpp"
    "src/services/network/CollectionImporter.cpp"
    "src/services/network/NeighborDiscoveryService.cpp"
    "src/services/network/AirOSClient.cpp"
    "src/system/TimeManager.cpp"
    "src/services/hid/HidManager.cpp"
    "src/services/hid/DuckyInterpreter.cpp"
    "lib/cjson/cJSON.c"
    "src/services/lua/LuaEngine.cpp"
    "src/services/lua/LuaBridge.cpp"
    "src/services/lua/LuaRunner.cpp"
    "src/services/lua/LuappManager.cpp"
    "src/services/security/LockService.cpp"
    "src/services/security/VaultService.cpp"
    "src/services/security/BleShieldService.cpp"
    "src/services/security/WifiShieldService.cpp"
    "src/services/security/WifiStrikeService.cpp"
    "src/services/security/wifi/wifi_radio.cpp"
    "src/services/ble/BleAdapter.cpp"
    "src/services/ble/BlePayloadRegistry.cpp"
    "src/services/ble/BleTransmitter.cpp"
    "src/services/security/kerberos/KerberosManager.cpp"
    "src/services/security/kerberos/TotpManager.cpp"
    "src/services/security/kerberos/kerberos_crypto.cpp"
    "src/services/security/kerberos/kerberos_core/authdata.cpp"
    "src/services/security/kerberos/kerberos_core/cbor_util.cpp"
    "src/services/security/kerberos/kerberos_core/cose.cpp"
    "src/services/security/kerberos/kerberos_core/cred_store.cpp"
    "src/services/security/kerberos/kerberos_core/ctap2.cpp"
    "src/services/security/kerberos/kerberos_core/ctaphid.cpp"
    "src/services/security/kerberos/kerberos_core/ctaphid_dispatch.cpp"
    "src/services/security/kerberos/kerberos_core/keywrap.cpp"
    "src/services/security/kerberos/kerberos_core/u2f.cpp"
    "src/services/security/kerberos/kerberos_cred_store_nvs.cpp"
    "src/services/security/kerberos/kerberos_pin_store_nvs.cpp"
    "lib/tinycbor/cborencoder.c"
    "lib/tinycbor/cborparser.c"
    "src/system/tts.cpp"
    ${HELIX_SRCS}
    ${LUA_SRCS}
    ${TIC80_SRCS}
)

# PicoTTS: Solo si NO está en LITE y NO está en TABLEHUB (o si CONFIG_CBDOS_PROFILE_FULL está activo)
if(NOT CONFIG_CBDOS_PROFILE_LITE AND NOT CONFIG_CBDOS_PRODUCT_TABLEHUB)
    list(APPEND CORE_SRCS 
        "src/services/tts/PicoTTSService.cpp"
        ${PICOTTS_SRCS}
    )
endif()

# Herramientas tácticas de Cyberdeck: Flasher, Cartuchos, Terminal y LanRecon
if(NOT CONFIG_CBDOS_PRODUCT_TABLEHUB)
    list(APPEND CORE_SRCS
        "src/services/security/wifi/BeaconEmitter.cpp"
        "src/services/security/wifi/MgmtEmitter.cpp"
        "src/services/cartridge/CartridgeManager.cpp"
        "src/terminal/LocalShellStreamAdapter.cpp"
        "src/terminal/SerialStreamAdapter.cpp"
        "src/terminal/SshStreamAdapter.cpp"
        "lib/libvterm/src/encoding.c"
        "lib/libvterm/src/keyboard.c"
        "lib/libvterm/src/mouse.c"
        "lib/libvterm/src/parser.c"
        "lib/libvterm/src/pen.c"
        "lib/libvterm/src/screen.c"
        "lib/libvterm/src/state.c"
        "lib/libvterm/src/unicode.c"
        "lib/libvterm/src/vterm.c"
        "src/ui/fonts/cbdos_font_mono_17.c"
        "src/ui/components/terminal/TerminalDisplay.cpp"
        "src/ui/components/terminal/TerminalCommandBar.cpp"
        "src/ui/components/terminal/SerialControlBar.cpp"
        "src/ui/components/terminal/SshControlBar.cpp"
        "src/ui/modals/SshConnectModal.cpp"
    )
endif()

# Módulo SDR (Software Defined Radio Companion): Solo si está habilitado en Kconfig / perfil
if(CONFIG_CBDOS_FEATURE_SDR)
    list(APPEND CORE_SRCS
        "src/services/sdr/sdr_cli.cpp"
        "src/services/sdr/esp_sdr_client.cpp"
        "src/services/sdr/sdr_dsp_engine.cpp"
    )
endif()

idf_component_register(
    SRCS 
        ${CORE_SRCS}
    INCLUDE_DIRS 
        "include"
        "assets"
        "src/system"
        "src/services/tts"
        "lib/picotts"
        "lib/picotts/lib"
        "src/ui"
        "src/ui/desktop"
        "src/ui/components"
        "src/ui/mascot"
        "src/services/security"
        "src/services/security/kerberos"
        "src/services/security/kerberos/kerberos_core"
        "lib/tinycbor"
        "src/services/security/wifi"
        "src/services/mesh/tlv"
        "src/services/mesh"
        "src/services/mesh/meshcore"
        "src/services/ble"
        "include/cbdos/meshcore"
        "src/services/cartridge"
        "src/services/audio"
        "lib/libhelix/src"
        "lib/libhelix/src/utils"
        "lib/libhelix/src/libhelix-mp3"
        "lib/libhelix/src/libhelix-aac"
        "src/services/network"
        "src/services/lua"
        "lib/liblua"
        "src/services/tic80"
        "lib/tic80/include"
        "lib/tic80/src"
        "lib/cjson"
        "src/terminal"
        "lib/libvterm/include"
        "lib/libvterm/src"
        "src/ui/fonts"
    REQUIRES 
        "esp_timer"
        "freertos"
        "lvgl__lvgl"
        "nvs_flash"
        "json"
        "esp_http_client"
        "driver"
        "app_update"
        "esp_partition"
        "mbedtls"
        "esp_driver_jpeg"
        "esp_driver_ppa"
        "espressif__esp_websocket_client"
        "espressif__esp_lvgl_port"
    PRIV_REQUIRES
        "main"
)

target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-maybe-uninitialized -Wno-unused-but-set-variable -Wno-unused-variable -Wno-implicit-fallthrough -Wno-unused-function)

target_compile_definitions(${COMPONENT_LIB} PUBLIC -DESP32 -DUSE_DEFAULT_STDLIB -DHELIX_LOGGING_ACTIVE=0 -DLUA_32BITS -DTIC_RUNTIME_STATIC -DTIC_BUILD_WITH_LUA=1 -DTIC80_FFT_UNSUPPORTED -DTIC80_LITE_NO_PNG)
target_compile_options(${COMPONENT_LIB} PUBLIC -Wno-error -Wno-format -Wno-unused-variable)

