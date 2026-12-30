set(APPS_SRCS
    "apps_registry.cpp"
    "settings/ConfigView.cpp"
    "settings/pages/NetworkManagerView.cpp"
    "settings/pages/RadioConfigView.cpp"
    "settings/pages/MeshConfigView.cpp"
    "settings/pages/PowerConfigView.cpp"
    "settings/pages/StorageConfigView.cpp"
    "settings/pages/TimeConfigView.cpp"
    "settings/pages/SecurityConfigView.cpp"
    "settings/pages/WallpaperConfigView.cpp"
    "settings/pages/ShellConfigView.cpp"
    "system/lua_runner/LuaRunnerView.cpp"
    "system/lua_runner/LuappView.cpp"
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
    "main/recorder/AudioRecorderView.cpp"
    "main/utilities/UtilitiesView.cpp"
    "main/utilities/CalculatorApp.cpp"
    "main/utilities/StopwatchApp.cpp"
    "main/utilities/PomodoroApp.cpp"
    "main/utilities/TodoApp.cpp"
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
