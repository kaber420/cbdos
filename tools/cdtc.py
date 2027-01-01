import sys
import json
import os

def main():
    if len(sys.argv) < 3:
        print("Usage: python cdtc.py <input.json> <output.h>")
        sys.exit(1)
        
    input_file = sys.argv[1]
    output_file = sys.argv[2]
    
    with open(input_file, 'r') as f:
        data = json.load(f)
        
    board_name = data.get("board", "Unknown")
    board_id = data.get("board_id", os.path.splitext(os.path.basename(input_file))[0])
    version = data.get("version", "Unknown")
    soc = data.get("soc", "unknown")
    silicon_rev = data.get("silicon_rev", "unknown")
    devices = data.get("devices", {})
    
    # 1. Extraer pines de expansion (JP1)
    expansion_pins = sorted(list(set(data.get("expansion", {}).get("jp1_allowed", []))))
    
    # 2. Extraer pines prohibidos (ej. Flash/PSRAM OPI)
    prohibited_pins = sorted(list(set(data.get("prohibited_pins", []))))
    
    # 3. Recolectar todos los pines del sistema base
    system_pins = []
    for dev_name, dev_config in devices.items():
        pins = dev_config.get("pins", {})
        for p_name, p_val in pins.items():
            if isinstance(p_val, int) and p_val >= 0:
                system_pins.append(p_val)
            elif isinstance(p_val, list):
                system_pins.extend([p for p in p_val if isinstance(p, int) and p >= 0])
    system_pins = sorted(list(set(system_pins)))
    
    # 4. Validaciones de integridad y solapamiento de hardware
    sys_set = set(system_pins)
    exp_set = set(expansion_pins)
    proh_set = set(prohibited_pins)
    
    collision_sys_exp = sys_set & exp_set
    if collision_sys_exp:
        sys.stderr.write(f"[CDTc Error] Colision critica de hardware: Pines compartidos entre sistema y expansion: {sorted(list(collision_sys_exp))}\n")
        sys.exit(1)
        
    collision_exp_proh = exp_set & proh_set
    if collision_exp_proh:
        sys.stderr.write(f"[CDTc Error] Colision critica: Pines prohibidos declarados en expansion: {sorted(list(collision_exp_proh))}\n")
        sys.exit(1)
        
    collision_sys_proh = sys_set & proh_set
    if collision_sys_proh:
        sys.stderr.write(f"[CDTc Error] Colision critica: Pines de sistema asignados a lineas prohibidas: {sorted(list(collision_sys_proh))}\n")
        sys.exit(1)
    
    # 5. Extraccion periferico por periferico
    # Display
    disp = devices.get("display", {})
    disp_driver = disp.get("driver", "unknown")
    disp_bus = disp.get("bus", "mipi_dpi")
    disp_res = disp.get("resolution", [480, 800])
    disp_fps = disp.get("fps", 60)
    disp_panel_header = disp.get("panel_header", "")
    disp_dsi = disp.get("dsi", {})
    dsi_lanes = disp_dsi.get("lanes", 2)
    dsi_lane_mbps = disp_dsi.get("lane_mbps", 500)
    dsi_dpi_clk = disp_dsi.get("dpi_clock_mhz", 34)
    dsi_hpw = disp_dsi.get("hpw", 12)
    dsi_hbp = disp_dsi.get("hbp", 42)
    dsi_hfp = disp_dsi.get("hfp", 42)
    dsi_vpw = disp_dsi.get("vpw", 2)
    dsi_vbp = disp_dsi.get("vbp", 8)
    dsi_vfp = disp_dsi.get("vfp", 166)
    dsi_ldo_ch = disp_dsi.get("ldo_channel", 3)
    dsi_ldo_mv = disp_dsi.get("ldo_voltage_mv", 2500)
    disp_pins = disp.get("pins", {})
    disp_rst = disp_pins.get("rst", -1)
    disp_bl = disp_pins.get("bl", -1)
    disp_cs = disp_pins.get("cs", -1)
    disp_sclk = disp_pins.get("sclk", -1)
    disp_d0 = disp_pins.get("d0", -1)
    disp_d1 = disp_pins.get("d1", -1)
    disp_d2 = disp_pins.get("d2", -1)
    disp_d3 = disp_pins.get("d3", -1)
    
    # Touchscreen
    touch = devices.get("touch_i2c0", {})
    touch_driver = touch.get("driver", "gt911")
    touch_pins = touch.get("pins", {})
    touch_sda = touch_pins.get("sda", -1)
    touch_scl = touch_pins.get("scl", -1)
    touch_rst = touch_pins.get("rst", -1)
    touch_int = touch_pins.get("int", -1)
    touch_port = touch.get("i2c_port", 0)
    touch_freq = touch.get("freq", 400000)
    touch_addr_str = str(touch.get("addr", "0x3B"))
    touch_swap_xy = bool(touch.get("swap_xy", False))
    touch_mirror_x = bool(touch.get("mirror_x", False))
    touch_mirror_y = bool(touch.get("mirror_y", False))
    
    # Audio
    audio = devices.get("audio_i2s", {})
    audio_codec = audio.get("codec", "es8311")
    audio_i2s_port = audio.get("i2s_port", 0)
    audio_i2c_port = audio.get("i2c_port", touch_port)
    audio_codec_addr = str(audio.get("codec_addr", "0x18"))
    audio_pins = audio.get("pins", {})
    audio_mclk = audio_pins.get("mclk", -1)
    audio_bclk = audio_pins.get("bclk", -1)
    audio_ws = audio_pins.get("ws", -1)
    audio_dout = audio_pins.get("dout", -1)
    audio_din = audio_pins.get("din", -1)
    audio_pa = audio_pins.get("pa", -1)
    has_mclk = audio.get("has_mclk", audio_mclk >= 0)
    
    # Storage (SDMMC / SPI)
    storage = devices.get("storage", devices.get("sdmmc", {}))
    storage_bus = storage.get("bus", "sdmmc" if "sdmmc" in devices else "spi")
    sd_ldo_ch = storage.get("ldo_channel", 4 if storage_bus == "sdmmc" else -1)
    sd_ldo_mv = storage.get("ldo_voltage_mv", 3300)
    storage_pins = storage.get("pins", {})
    # Pines SDMMC
    sd_d0 = storage_pins.get("d0", -1)
    sd_d1 = storage_pins.get("d1", -1)
    sd_d2 = storage_pins.get("d2", -1)
    sd_d3 = storage_pins.get("d3", -1)
    sd_clk = storage_pins.get("clk", -1)
    sd_cmd = storage_pins.get("cmd", -1)
    # Pines SPI
    sd_cs = storage_pins.get("cs", -1)
    sd_mosi = storage_pins.get("mosi", -1)
    sd_sck = storage_pins.get("sck", -1)
    sd_miso = storage_pins.get("miso", -1)
    
    if storage_bus == "spi":
        if sd_clk == -1 and sd_sck >= 0:
            sd_clk = sd_sck
        if sd_cmd == -1 and sd_mosi >= 0:
            sd_cmd = sd_mosi
        if sd_d0 == -1 and sd_miso >= 0:
            sd_d0 = sd_miso
            
    # Console & USB
    console_pins = devices.get("console_uart0", {}).get("pins", {})
    console_tx = console_pins.get("tx", -1)
    console_rx = console_pins.get("rx", -1)
    
    usb_pins = devices.get("usb_cdc", {}).get("pins", {})
    usb_dm = usb_pins.get("dm", -1)
    usb_dp = usb_pins.get("dp", -1)
    
    flasher_dev = devices.get("flasher", {})
    flasher_has_usb_host = bool(flasher_dev.get("usb_host", False))
    flasher_header_name = flasher_dev.get("header_name", "")
    flasher_pins = flasher_dev.get("pins", {})
    flasher_tx = flasher_pins.get("tx", -1)
    flasher_rx = flasher_pins.get("rx", -1)
    flasher_def = flasher_dev.get("default_uart", {})
    flasher_def_tx = flasher_def.get("tx", flasher_tx)
    flasher_def_rx = flasher_def.get("rx", flasher_rx)
    flasher_def_boot = flasher_def.get("boot", -1)
    flasher_def_rst = flasher_def.get("rst", -1)
    flasher_c6 = flasher_dev.get("c6_uart", {})
    flasher_c6_tx = flasher_c6.get("tx", -1)
    flasher_c6_rx = flasher_c6.get("rx", -1)
    flasher_c6_boot = flasher_c6.get("boot", -1)
    c6_reset_for_flash = devices.get("coprocessor_c6", {}).get("pins", {}).get("reset", -1)
    flasher_c6_rst = flasher_c6.get("rst", c6_reset_for_flash if flasher_c6 else -1)
    flasher_has_c6_uart = (flasher_c6_tx >= 0 and flasher_c6_rx >= 0)
    
    # Coprocesador C6
    has_coprocessor = "coprocessor_c6" in devices
    c6 = devices.get("coprocessor_c6", {})
    c6_pins = c6.get("pins", {})
    c6_sdio = c6_pins.get("sdio", []) if has_coprocessor else []
    c6_reset = c6_pins.get("reset", -1) if has_coprocessor else -1
    c6_handshake = c6_pins.get("handshake", -1) if has_coprocessor else -1
    
    # Sensores y Botones
    battery = devices.get("battery_sensor", {}).get("pins", {})
    buttons = devices.get("system_buttons", {}).get("pins", {})
    bat_adc = battery.get("bat_adc", -1)
    btn_boot = buttons.get("boot", -1)

    # Ethernet
    has_ethernet = "ethernet" in devices
    eth = devices.get("ethernet", {})
    eth_phy = eth.get("phy", "none") if has_ethernet else "none"
    eth_iface = eth.get("interface", "rmii") if has_ethernet else "none"
    eth_phy_addr = eth.get("phy_addr", -1) if has_ethernet else -1
    eth_pins = eth.get("pins", {}) if has_ethernet else {}
    eth_mdc = eth_pins.get("mdc", -1)
    eth_mdio = eth_pins.get("mdio", -1)
    eth_rst = eth_pins.get("rst", -1)
    eth_clk = eth_pins.get("clk", -1)
    eth_tx_en = eth_pins.get("tx_en", -1)
    eth_txd0 = eth_pins.get("txd0", -1)
    eth_txd1 = eth_pins.get("txd1", -1)
    eth_crs_dv = eth_pins.get("crs_dv", -1)
    eth_rxd0 = eth_pins.get("rxd0", -1)
    eth_rxd1 = eth_pins.get("rxd1", -1)

    # Camara (MIPI-CSI / DVP)
    has_camera = "camera" in devices
    cam = devices.get("camera", {})
    cam_bus = cam.get("bus", "none") if has_camera else "none"
    cam_i2c_port = cam.get("i2c_port", touch_port) if has_camera else -1
    cam_sccb_freq = cam.get("sccb_freq", 100000) if has_camera else 0
    cam_lanes = cam.get("lanes", 2) if has_camera else 0
    cam_pins = cam.get("pins", {}) if has_camera else {}
    cam_sda = cam_pins.get("sda", -1)
    cam_scl = cam_pins.get("scl", -1)
    cam_reset = cam_pins.get("reset", -1)
    cam_pwdn = cam_pins.get("pwdn", -1)
    cam_xclk = cam_pins.get("xclk", -1)

    # Reloj RTC externo (I2C)
    has_rtc = "rtc" in devices
    rtc_dev = devices.get("rtc", {})
    rtc_driver = rtc_dev.get("driver", "none") if has_rtc else "none"
    rtc_i2c_port = rtc_dev.get("i2c_port", touch_port) if has_rtc else -1
    rtc_addr_str = str(rtc_dev.get("addr", "0x00")) if has_rtc else "0x00"
    rtc_freq = rtc_dev.get("freq", 0) if has_rtc else 0
    
    # Generacion del Header C++
    header_content = f"""// AUTO-GENERATED FILE. DO NOT EDIT.
// Generated by tools/cdtc.py from {os.path.basename(input_file)}
// Board: {board_name} (v{version}) - SoC: {soc}

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace cbdos {{
namespace board {{

// 0. Informacion General de Placa
constexpr const char* BOARD_ID = "{board_id}";
constexpr const char* BOARD_NAME = "{board_name}";
constexpr const char* BOARD_VERSION = "{version}";
constexpr const char* SOC_TYPE = "{soc}";
constexpr const char* SILICON_REV = "{silicon_rev}";

// Pines de expansion disponibles (Cabecera JP1 Whitelist)
constexpr size_t NUM_EXPANSION_PINS = {len(expansion_pins)};
constexpr std::array<int, NUM_EXPANSION_PINS> EXPANSION_PINS = {{
    {', '.join(map(str, expansion_pins))}
}};

// Pines asignados a perifericos del sistema base
constexpr size_t NUM_SYSTEM_PINS = {len(system_pins)};
constexpr std::array<int, NUM_SYSTEM_PINS> SYSTEM_PINS = {{
    {', '.join(map(str, system_pins))}
}};

// Pines estrictamente prohibidos (Flash/PSRAM OPI)
constexpr size_t NUM_PROHIBITED_PINS = {len(prohibited_pins)};
constexpr std::array<int, NUM_PROHIBITED_PINS> PROHIBITED_PINS = {{
    {', '.join(map(str, prohibited_pins))}
}};

// 1. Pantalla
namespace display {{
    constexpr const char* DRIVER = "{disp_driver}";
    constexpr const char* BUS = "{disp_bus}";
    constexpr const char* PANEL_HEADER = "{disp_panel_header}";
    constexpr int WIDTH = {disp_res[0]};
    constexpr int HEIGHT = {disp_res[1]};
    constexpr int FPS = {disp_fps};
    constexpr int DSI_LANES = {dsi_lanes};
    constexpr int DSI_LANE_MBPS = {dsi_lane_mbps};
    constexpr int DPI_CLOCK_MHZ = {dsi_dpi_clk};
    constexpr int HSYNC_PW = {dsi_hpw};
    constexpr int HSYNC_BP = {dsi_hbp};
    constexpr int HSYNC_FP = {dsi_hfp};
    constexpr int VSYNC_PW = {dsi_vpw};
    constexpr int VSYNC_BP = {dsi_vbp};
    constexpr int VSYNC_FP = {dsi_vfp};
    constexpr int LDO_CHANNEL = {dsi_ldo_ch};
    constexpr int LDO_VOLTAGE_MV = {dsi_ldo_mv};
    constexpr int PIN_RST = {disp_rst};
    constexpr int PIN_BL = {disp_bl};
    // Pines bus QSPI (si aplica)
    constexpr int PIN_CS = {disp_cs};
    constexpr int PIN_SCLK = {disp_sclk};
    constexpr int PIN_D0 = {disp_d0};
    constexpr int PIN_D1 = {disp_d1};
    constexpr int PIN_D2 = {disp_d2};
    constexpr int PIN_D3 = {disp_d3};
}}

// 2. Touchscreen (I2C)
namespace touch {{
    constexpr const char* DRIVER = "{touch_driver}";
    constexpr int PIN_SDA = {touch_sda};
    constexpr int PIN_SCL = {touch_scl};
    constexpr int PIN_RST = {touch_rst};
    constexpr int PIN_INT = {touch_int};
    constexpr int I2C_PORT = {touch_port};
    constexpr uint32_t I2C_FREQ = {touch_freq};
    constexpr uint8_t I2C_ADDR = {touch_addr_str};
    constexpr bool SWAP_XY = {'true' if touch_swap_xy else 'false'};
    constexpr bool MIRROR_X = {'true' if touch_mirror_x else 'false'};
    constexpr bool MIRROR_Y = {'true' if touch_mirror_y else 'false'};
}}

// 3. Audio (I2S + Codec)
namespace audio {{
    constexpr const char* CODEC = "{audio_codec}";
    constexpr int I2S_PORT = {audio_i2s_port};
    constexpr int I2C_PORT = {audio_i2c_port};
    constexpr uint8_t CODEC_ADDR = {audio_codec_addr};
    constexpr bool HAS_MCLK = {'true' if has_mclk else 'false'};
    constexpr int PIN_MCLK = {audio_mclk};
    constexpr int PIN_BCLK = {audio_bclk};
    constexpr int PIN_WS = {audio_ws};
    constexpr int PIN_DOUT = {audio_dout};
    constexpr int PIN_DIN = {audio_din};
    constexpr int PIN_PA = {audio_pa};
}}

// 4. Tarjeta MicroSD (SDMMC / SPI)
namespace sdcard {{
    constexpr const char* BUS = "{storage_bus}";
    constexpr int LDO_CHANNEL = {sd_ldo_ch};
    constexpr int LDO_VOLTAGE_MV = {sd_ldo_mv};
    // Pines SDMMC
    constexpr int PIN_D0 = {sd_d0};
    constexpr int PIN_D1 = {sd_d1};
    constexpr int PIN_D2 = {sd_d2};
    constexpr int PIN_D3 = {sd_d3};
    constexpr int PIN_CLK = {sd_clk};
    constexpr int PIN_CMD = {sd_cmd};
    // Pines SPI
    constexpr int PIN_CS = {sd_cs};
    constexpr int PIN_MOSI = {sd_mosi};
    constexpr int PIN_SCK = {sd_sck};
    constexpr int PIN_MISO = {sd_miso};
}}

// 5. Consola Serie (UART0) & USB Nativo
namespace console {{
    constexpr int PIN_TX = {console_tx};
    constexpr int PIN_RX = {console_rx};
    constexpr int PIN_USB_DM = {usb_dm};
    constexpr int PIN_USB_DP = {usb_dp};
}}

// 6. Flasher Externo
namespace flasher {{
    constexpr bool HAS_USB_HOST = {'true' if flasher_has_usb_host else 'false'};
    constexpr const char* HEADER_NAME = "{flasher_header_name}";
    constexpr int PIN_TX = {flasher_tx};
    constexpr int PIN_RX = {flasher_rx};
    constexpr int DEFAULT_TX = {flasher_def_tx};
    constexpr int DEFAULT_RX = {flasher_def_rx};
    constexpr int DEFAULT_BOOT = {flasher_def_boot};
    constexpr int DEFAULT_RST = {flasher_def_rst};
    constexpr bool HAS_C6_UART = {'true' if flasher_has_c6_uart else 'false'};
    constexpr int C6_TX = {flasher_c6_tx};
    constexpr int C6_RX = {flasher_c6_rx};
    constexpr int C6_BOOT = {flasher_c6_boot};
    constexpr int C6_RST = {flasher_c6_rst};
}}

// 7. Coprocesador ESP32-C6 (SDIO)
namespace coprocessor {{
    constexpr bool HAS_COPROCESSOR = {'true' if has_coprocessor else 'false'};
    constexpr size_t NUM_SDIO_PINS = {len(c6_sdio)};
    constexpr std::array<int, NUM_SDIO_PINS> PINS_SDIO = {{{', '.join(map(str, c6_sdio))}}};
    constexpr int PIN_RESET = {c6_reset};
    constexpr int PIN_HANDSHAKE = {c6_handshake};
}}

// 8. Sensores
namespace sensors {{
    constexpr int PIN_BATTERY_ADC = {bat_adc};
}}

// 9. Botones Fisicos
namespace buttons {{
    constexpr int PIN_BOOT = {btn_boot};
}}

// 10. Ethernet (RMII / SPI)
namespace ethernet {{
    constexpr bool HAS_ETHERNET = {'true' if has_ethernet else 'false'};
    constexpr const char* PHY = "{eth_phy}";
    constexpr const char* INTERFACE = "{eth_iface}";
    constexpr int PHY_ADDR = {eth_phy_addr};
    constexpr int PIN_MDC = {eth_mdc};
    constexpr int PIN_MDIO = {eth_mdio};
    constexpr int PIN_RST = {eth_rst};
    constexpr int PIN_CLK = {eth_clk};
    constexpr int PIN_TX_EN = {eth_tx_en};
    constexpr int PIN_TXD0 = {eth_txd0};
    constexpr int PIN_TXD1 = {eth_txd1};
    constexpr int PIN_CRS_DV = {eth_crs_dv};
    constexpr int PIN_RXD0 = {eth_rxd0};
    constexpr int PIN_RXD1 = {eth_rxd1};
}}

// 11. Camara (MIPI-CSI / DVP)
namespace camera {{
    constexpr bool HAS_CAMERA = {'true' if has_camera else 'false'};
    constexpr const char* BUS = "{cam_bus}";
    constexpr int I2C_PORT = {cam_i2c_port};
    constexpr uint32_t SCCB_FREQ = {cam_sccb_freq};
    constexpr int LANES = {cam_lanes};
    constexpr int PIN_SDA = {cam_sda};
    constexpr int PIN_SCL = {cam_scl};
    constexpr int PIN_RESET = {cam_reset};
    constexpr int PIN_PWDN = {cam_pwdn};
    constexpr int PIN_XCLK = {cam_xclk};
}}

// 12. Reloj RTC (I2C)
namespace rtc {{
    constexpr bool SUPPORTED = {'true' if has_rtc else 'false'};
    constexpr const char* DRIVER = "{rtc_driver}";
    constexpr int I2C_PORT = {rtc_i2c_port};
    constexpr uint8_t I2C_ADDR = {rtc_addr_str};
    constexpr uint32_t I2C_FREQ = {rtc_freq};
}}

}} // namespace board
}} // namespace cbdos
"""

    os.makedirs(os.path.dirname(os.path.abspath(output_file)), exist_ok=True)
    with open(output_file, 'w') as f:
        f.write(header_content)
        
    print(f"Successfully generated {output_file} ({len(expansion_pins)} expansion pins, {len(system_pins)} system pins, bus={storage_bus}).")

if __name__ == "__main__":
    main()
