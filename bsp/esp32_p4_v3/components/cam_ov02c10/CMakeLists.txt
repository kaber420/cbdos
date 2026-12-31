# SPDX-FileCopyrightText: 2024 Espressif Systems (Shanghai) CO LTD
# SPDX-License-Identifier: Apache-2.0
#
# Componente local adaptado para CBDos desde la referencia:
#   references/ESP32_P4_Launcher/drivers/espressif__esp_cam_sensor/sensors/ov02c10
# Motivo: espressif/esp_cam_sensor 2.7.0 no incluye el sensor OV02C10 (JC1060P470C).

idf_component_register(
    SRCS "ov02c10.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "private_include"
    REQUIRES
        "espressif__esp_cam_sensor"
        "espressif__esp_sccb_intf"
        "esp_driver_gpio"
        "driver"
)

if(CONFIG_CAMERA_OV02C10)
    idf_build_set_property(ESP_IPA_JSON_CONFIG_FILE_PATH "${CMAKE_CURRENT_LIST_DIR}/cfg/ov02c10_default.json" APPEND)
endif()

if(CONFIG_CAMERA_OV02C10 AND CONFIG_CAMERA_OV02C10_AUTO_DETECT_MIPI_INTERFACE_SENSOR)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-u ov02c10_detect")
endif()
