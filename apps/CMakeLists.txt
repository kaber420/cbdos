set(APPS_GEN_CPP "${CMAKE_CURRENT_BINARY_DIR}/apps_registry_gen.cpp")
execute_process(
    COMMAND python3 "${CMAKE_CURRENT_LIST_DIR}/../tools/gen_apps.py"
            "${CMAKE_CURRENT_LIST_DIR}"
            "${APPS_GEN_CPP}"
    RESULT_VARIABLE GEN_APPS_RES
)
if(NOT GEN_APPS_RES EQUAL 0)
    message(FATAL_ERROR "gen_apps.py failed with exit code ${GEN_APPS_RES}")
endif()

set(APPS_SRCS
    "${APPS_GEN_CPP}"
    "settings/ConfigView.cpp"
    "settings/pages/NetworkManagerView.cpp"
    "settings/pages/RadioConfigView.cpp"
    "settings/pages/MeshConfigView.cpp"
    "settings/pages/PowerConfigView.cpp"
    "settings/pages/StorageConfigView.cpp"
    "settings/pages/TimeConfigView.cpp"
    "settings/pages/SecurityConfigView.cpp"
    "settings/pages/WallpaperConfigView.cpp"
    "settings/pages/WallpaperEditorView.cpp"
    "settings/pages/ShellConfigView.cpp"
    "settings/pages/PermissionsConfigView.cpp"
    "settings/pages/TaskManagerView.cpp"
    "settings/pages/SystemInfoView.cpp"
    "system/lua_runner/LuaRunnerView.cpp"
    "system/lua_runner/LuappView.cpp"
    "system/tic80/Tic80View.cpp"
    "debug/lottie_test/LottieTestView.cpp"
    "debug/landscape_test/LandscapeTestView.cpp"
    "main/files/FileManagerView.cpp"
    "main/editor/TextEditorView.cpp"
    "main/music/MusicPlayerView.cpp"
    "main/radio/RadioView.cpp"
    "main/radio/RadioView_PlayerBar.cpp"
    "main/radio/RadioView_Favorites.cpp"
    "main/radio/RadioView_Explore.cpp"
    "main/radio/RadioView_Modals.cpp"
    "main/radio/RadioView_AddManual.cpp"
    "main/gallery/GalleryListView.cpp"
    "main/gallery/GalleryView.cpp"
    "main/camera/CameraView.cpp"
    "main/recorder/AudioRecorderView.cpp"
    "main/utilities/UtilitiesView.cpp"
    "main/utilities/CalculatorApp.cpp"
    "main/utilities/StopwatchApp.cpp"
    "main/utilities/PomodoroApp.cpp"
    "main/utilities/TodoApp.cpp"
    "main/browser/TlvBrowserView.cpp"
    "main/hid/HidView.cpp"
    "main/deck/DeckView.cpp"
    "main/meshcore/MeshCoreView.cpp"
    "main/meshcore/MeshCoreView_Channels.cpp"
    "main/meshcore/MeshCoreView_Radio.cpp"
    "main/meshcore/MeshCoreView_Contacts.cpp"
    "main/meshcore/MeshCoreView_Map.cpp"
    "main/meshcore/MeshCoreView_Winks.cpp"
    "main/kerberos/KerberosView.cpp"
)

if(CONFIG_CBDOS_PRODUCT_TABLEHUB)
    list(APPEND APPS_SRCS
        "main/tablehub/TableHubKdsView.cpp"
        "main/tablehub/TableHubTabletopView.cpp"
    )
endif()

if(NOT CONFIG_CBDOS_PRODUCT_TABLEHUB)
    list(APPEND APPS_SRCS
        "system/cartridge/CartridgeView.cpp"
        "main/flasher/FlasherView.cpp"
        "main/lan_recon/LanReconView.cpp"
        "main/rest_prober/RestProberView.cpp"
        "main/rest_prober/RestProberView_ControlBar.cpp"
        "main/rest_prober/RestProberView_Headers.cpp"
        "main/rest_prober/RestProberView_Body.cpp"
        "main/rest_prober/RestProberView_Response.cpp"
        "main/rest_prober/RestProberView_Collections.cpp"
        "main/rest_prober/RestProberView_Modals.cpp"
        "main/omniwisp/OmniwispView.cpp"
        "main/omniwisp/OmniwispMainView.cpp"
        "main/omniwisp/OmniwispDiscoveryView.cpp"
        "main/omniwisp/OmniwispSettingsView.cpp"
        "main/omniwisp/OmniwispSectorDetailView.cpp"
        "main/omniwisp/OmniwispCpeDetailView.cpp"
        "main/omniwisp/OmniwispAddGroupModal.cpp"
        "main/omniwisp/OmniwispAddApModal.cpp"
        "main/terminal/TerminalView.cpp"
        "main/wifi_shield/WifiShieldView.cpp"
        "main/ble_shield/BleShieldView.cpp"
        "main/wifi_strike/WifiStrikeView.cpp"
        "main/ble_strike/BleStrikeView.cpp"
    )
endif()

if(CONFIG_CBDOS_FEATURE_SDR)
    list(APPEND APPS_SRCS
        "main/sdr/SdrView.cpp"
    )
endif()

if(CONFIG_CBDOS_ENABLE_KVM)
    list(APPEND APPS_SRCS
        "debug/kvm_client/KvmClientService.cpp"
        "debug/kvm_client/KvmP4Decoder.cpp"
        "debug/kvm_client/KvmClientView.cpp"
    )
endif()

idf_component_register(
    SRCS
        ${APPS_SRCS}
    INCLUDE_DIRS
        "."
    REQUIRES
        "core"
        "lvgl__lvgl"
)

target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-maybe-uninitialized -Wno-unused-but-set-variable -Wno-unused-variable -Wno-implicit-fallthrough -Wno-unused-function -Wno-format)
set_property(TARGET ${COMPONENT_LIB} PROPERTY LINK_INTERFACE_MULTIPLICITY 3)
