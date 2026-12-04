#include "cbdos/network.hpp"
#include "cbdos_device_tree.h"
#include <esp_wifi.h>
#include <esp_eth.h>
#include <esp_eth_netif_glue.h>
#include <esp_mac.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <nvs_flash.h>
#include <esp_log.h>
#include <lwip/inet.h>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>
#include <cstring>
#include <cstdio>

static const char* TAG = "CBDOS_NET_P4";

namespace cbdos {
namespace bsp {

class P4NetworkAdapter : public network::INetworkAdapter {
public:
    ~P4NetworkAdapter() override = default;

    bool init() override {
        if (m_wifi_initialized) {
            return true;
        }

        ESP_LOGI(TAG, "Inicializando subsistema Wi-Fi (ESP-Hosted SDIO)...");
        ensureNetifStack();

        if (!m_sta_netif) {
            m_sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
            if (!m_sta_netif) {
                m_sta_netif = esp_netif_create_default_wifi_sta();
            }
        }

        wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
        esp_err_t err = esp_wifi_init(&cfg);
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
            ESP_LOGE(TAG, "Fallo esp_wifi_init: %s", esp_err_to_name(err));
            m_wifi_status = network::NetStatus::Error;
            return false;
        }

        esp_event_handler_instance_t instance_any_id;
        esp_event_handler_instance_t instance_got_ip;
        esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, this, &instance_any_id);
        esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, this, &instance_got_ip);

        // El scan del gestor pudo arrancar el wifi antes de existir el netif;
        // parar y rearrancar deja el orden canonico: netif -> start -> connect.
        esp_wifi_stop();
        esp_wifi_set_mode(WIFI_MODE_STA);
        esp_wifi_start();
        esp_wifi_set_ps(WIFI_PS_NONE);

        m_wifi_initialized = true;
        m_wifi_status = network::NetStatus::Disconnected;
        return true;
    }

    bool connectWifi(const char* ssid, const char* password) override {
        ESP_LOGI(TAG, "Solicitando conexion Wi-Fi -> SSID: '%s', Pass: '%s'", ssid ? ssid : "(null)", (password && strlen(password) > 0) ? "******" : "(vacio)");
        if (!ssid || strlen(ssid) == 0) {
            ESP_LOGW(TAG, "SSID nulo o vacio, cancelando conexion");
            return false;
        }
        if (!m_wifi_initialized && !init()) {
            ESP_LOGE(TAG, "Fallo al inicializar subsistema de red");
            return false;
        }

        // Asegurar DHCP habilitado
        if (m_sta_netif) {
            esp_netif_dhcpc_start(m_sta_netif);
        }

        wifi_config_t wifi_config;
        std::memset(&wifi_config, 0, sizeof(wifi_config));
        std::strncpy((char*)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1);
        if (password && strlen(password) > 0) {
            std::strncpy((char*)wifi_config.sta.password, password, sizeof(wifi_config.sta.password) - 1);
            wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
        } else {
            wifi_config.sta.threshold.authmode = WIFI_AUTH_OPEN;
        }
        wifi_config.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
        wifi_config.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;

        m_wifi_status = network::NetStatus::Connecting;
        m_wifi_ip = "0.0.0.0";

        ESP_LOGI(TAG, "Iniciando esp_wifi_connect()...");
        esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
        esp_err_t err = esp_wifi_connect();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Fallo esp_wifi_connect: %s", esp_err_to_name(err));
            m_wifi_status = network::NetStatus::Error;
            return false;
        }

        ESP_LOGI(TAG, "esp_wifi_connect() enviado con exito al C6");
        return true;
    }

    bool connectWifiStatic(const char* ssid, const char* password, const char* ip, const char* gateway, const char* subnet, const char* dns) override {
        if (!ssid || strlen(ssid) == 0) return false;
        if (!m_wifi_initialized && !init()) return false;

        if (m_sta_netif && ip && gateway) {
            esp_netif_dhcpc_stop(m_sta_netif);

            esp_netif_ip_info_t ip_info;
            std::memset(&ip_info, 0, sizeof(ip_info));
            ip_info.ip.addr = esp_ip4addr_aton(ip);
            ip_info.gw.addr = esp_ip4addr_aton(gateway);
            ip_info.netmask.addr = esp_ip4addr_aton(subnet ? subnet : "255.255.255.0");

            esp_netif_set_ip_info(m_sta_netif, &ip_info);

            if (dns && strlen(dns) > 0) {
                esp_netif_dns_info_t dns_info;
                dns_info.ip.u_addr.ip4.addr = esp_ip4addr_aton(dns);
                dns_info.ip.type = ESP_IPADDR_TYPE_V4;
                esp_netif_set_dns_info(m_sta_netif, ESP_NETIF_DNS_MAIN, &dns_info);
            }
        }

        return connectWifi(ssid, password);
    }

    void disconnectWifi() override {
        if (m_wifi_initialized) {
            esp_wifi_disconnect();
        }
        m_wifi_status = network::NetStatus::Disconnected;
        m_wifi_ip = "0.0.0.0";
        m_rssi = -127;
        network::notifyStateChanged();
    }

    network::NetStatus getStatus() const override {
        if (m_eth_status == network::NetStatus::Connected || m_wifi_status == network::NetStatus::Connected) {
            return network::NetStatus::Connected;
        }
        if (m_eth_status == network::NetStatus::Connecting || m_wifi_status == network::NetStatus::Connecting) {
            return network::NetStatus::Connecting;
        }
        if (m_eth_status == network::NetStatus::Error || m_wifi_status == network::NetStatus::Error) {
            return network::NetStatus::Error;
        }
        return network::NetStatus::Disconnected;
    }

    bool isConnected() const override {
        return (m_eth_status == network::NetStatus::Connected) || (m_wifi_status == network::NetStatus::Connected);
    }

    bool isWifiConnected() const override {
        return (m_wifi_status == network::NetStatus::Connected);
    }

    std::string getIpAddress() const override {
        if (m_eth_status == network::NetStatus::Connected) {
            return m_eth_ip;
        }
        return m_wifi_ip;
    }

    int8_t getRssi() const override {
        if (m_wifi_status == network::NetStatus::Connected) {
            wifi_ap_record_t ap_info;
            if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
                m_rssi = ap_info.rssi;
                return m_rssi;
            }
        }
        return -127;
    }

    bool hasEthernet() const override {
        return cbdos::board::ethernet::HAS_ETHERNET;
    }

    bool setEthernetEnabled(bool enable) override {
        if (!hasEthernet()) return false;
        if (enable) {
            if (!ensureEthernetInstalled()) {
                m_eth_status = network::NetStatus::Error;
                network::notifyStateChanged();
                return false;
            }
            applyEthIpMode();
            m_eth_enabled = true;
            if (!m_eth_link_up) {
                m_eth_status = network::NetStatus::Disconnected;
            }
            network::notifyStateChanged();
            spawnEthControlTask(true);
            return true;
        } else {
            m_eth_enabled = false;
            m_eth_link_up = false;
            m_eth_status = network::NetStatus::Disconnected;
            m_eth_ip = "0.0.0.0";
            network::notifyStateChanged();
            if (m_eth_handle) {
                spawnEthControlTask(false);
            }
            return true;
        }
    }

    bool configureEthernetStatic(const char* ip, const char* gateway, const char* subnet, const char* dns) override {
        if (!hasEthernet() || !ip || !ip[0]) return false;
        m_eth_use_static = true;
        m_eth_static_ip = ip;
        m_eth_static_gw = gateway ? gateway : "";
        m_eth_static_mask = (subnet && subnet[0]) ? subnet : "255.255.255.0";
        m_eth_static_dns = dns ? dns : "";
        if (m_eth_netif) {
            applyEthIpMode();
            if (m_eth_link_up) {
                m_eth_ip = m_eth_static_ip;
                m_eth_subnet = m_eth_static_mask;
                m_eth_gw = m_eth_static_gw;
                m_eth_dns = m_eth_static_dns;
                m_eth_status = network::NetStatus::Connected;
            }
            network::notifyStateChanged();
        }
        return true;
    }

    bool configureEthernetDhcp() override {
        if (!hasEthernet()) return false;
        m_eth_use_static = false;
        if (m_eth_netif) {
            applyEthIpMode();
            if (m_eth_link_up) {
                m_eth_status = network::NetStatus::Connecting;
            }
            network::notifyStateChanged();
        }
        return true;
    }

    network::EthernetInfo getEthernetInfo() const override {
        network::EthernetInfo info;
        info.supported = hasEthernet();
        info.enabled = m_eth_enabled;
        info.linkUp = m_eth_link_up;
        info.status = m_eth_status;
        info.ip = m_eth_ip;
        info.subnet = m_eth_subnet;
        info.gateway = m_eth_gw;
        info.dns = m_eth_dns;
        info.mac = m_eth_mac;
        if (m_eth_netif && m_eth_link_up) {
            esp_netif_ip_info_t ip_info;
            if (esp_netif_get_ip_info(m_eth_netif, &ip_info) == ESP_OK && ip_info.ip.addr != 0) {
                char buf[IP4ADDR_STRLEN_MAX];
                esp_ip4addr_ntoa(&ip_info.ip, buf, sizeof(buf));
                info.ip = buf;
                esp_ip4addr_ntoa(&ip_info.netmask, buf, sizeof(buf));
                info.subnet = buf;
                esp_ip4addr_ntoa(&ip_info.gw, buf, sizeof(buf));
                info.gateway = buf;
            }
            esp_netif_dns_info_t dns_info;
            if (esp_netif_get_dns_info(m_eth_netif, ESP_NETIF_DNS_MAIN, &dns_info) == ESP_OK &&
                dns_info.ip.u_addr.ip4.addr != 0) {
                char buf[IP4ADDR_STRLEN_MAX];
                esp_ip4addr_ntoa(&dns_info.ip.u_addr.ip4, buf, sizeof(buf));
                info.dns = buf;
            }
        }
        return info;
    }

private:
    void ensureNetifStack() {
        if (m_netif_stack_ready) return;

        esp_err_t ret = nvs_flash_init();
        if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
            ESP_ERROR_CHECK(nvs_flash_erase());
            ret = nvs_flash_init();
        }
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Fallo nvs_flash_init: %s", esp_err_to_name(ret));
        }

        esp_err_t err = esp_netif_init();
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
            ESP_LOGE(TAG, "Fallo esp_netif_init: %s", esp_err_to_name(err));
        }

        err = esp_event_loop_create_default();
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
            ESP_LOGE(TAG, "Fallo esp_event_loop_create_default: %s", esp_err_to_name(err));
        }

        m_netif_stack_ready = true;
    }

    bool ensureEthernetInstalled() {
        if (!hasEthernet()) return false;
        if (m_eth_handle != nullptr) return true;

        ensureNetifStack();

        eth_mac_config_t mac_cfg = ETH_MAC_DEFAULT_CONFIG();
        eth_esp32_emac_config_t emac_cfg = ETH_ESP32_EMAC_DEFAULT_CONFIG();
        emac_cfg.smi_gpio.mdc_num = cbdos::board::ethernet::PIN_MDC;
        emac_cfg.smi_gpio.mdio_num = cbdos::board::ethernet::PIN_MDIO;
        emac_cfg.clock_config.rmii.clock_mode = EMAC_CLK_EXT_IN;
        emac_cfg.clock_config.rmii.clock_gpio = (emac_rmii_clock_gpio_t)cbdos::board::ethernet::PIN_CLK;
        if (cbdos::board::ethernet::PIN_TX_EN >= 0) {
            emac_cfg.emac_dataif_gpio.rmii.tx_en_num = cbdos::board::ethernet::PIN_TX_EN;
            emac_cfg.emac_dataif_gpio.rmii.txd0_num = cbdos::board::ethernet::PIN_TXD0;
            emac_cfg.emac_dataif_gpio.rmii.txd1_num = cbdos::board::ethernet::PIN_TXD1;
            emac_cfg.emac_dataif_gpio.rmii.crs_dv_num = cbdos::board::ethernet::PIN_CRS_DV;
            emac_cfg.emac_dataif_gpio.rmii.rxd0_num = cbdos::board::ethernet::PIN_RXD0;
            emac_cfg.emac_dataif_gpio.rmii.rxd1_num = cbdos::board::ethernet::PIN_RXD1;
        }

        eth_phy_config_t phy_cfg = ETH_PHY_DEFAULT_CONFIG();
        phy_cfg.phy_addr = cbdos::board::ethernet::PHY_ADDR;
        phy_cfg.reset_gpio_num = cbdos::board::ethernet::PIN_RST;

        esp_eth_mac_t* mac = esp_eth_mac_new_esp32(&emac_cfg, &mac_cfg);
        esp_eth_phy_t* phy = esp_eth_phy_new_ip101(&phy_cfg);
        if (!mac || !phy) {
            ESP_LOGE(TAG, "Fallo al crear MAC/PHY IP101");
            if (mac) mac->del(mac);
            if (phy) phy->del(phy);
            return false;
        }

        esp_eth_config_t eth_cfg = ETH_DEFAULT_CONFIG(mac, phy);
        esp_err_t err = esp_eth_driver_install(&eth_cfg, &m_eth_handle);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Fallo esp_eth_driver_install: %s", esp_err_to_name(err));
            mac->del(mac);
            phy->del(phy);
            m_eth_handle = nullptr;
            return false;
        }

        esp_netif_inherent_config_t inherent = ESP_NETIF_INHERENT_DEFAULT_ETH();
        inherent.route_prio = 150;
        esp_netif_config_t net_cfg = {};
        net_cfg.base = &inherent;
        net_cfg.stack = ESP_NETIF_NETSTACK_DEFAULT_ETH;
        m_eth_netif = esp_netif_new(&net_cfg);
        if (!m_eth_netif) {
            ESP_LOGE(TAG, "Fallo esp_netif_new para Ethernet");
            return false;
        }

        m_eth_glue = esp_eth_new_netif_glue(m_eth_handle);
        if (!m_eth_glue || esp_netif_attach(m_eth_netif, m_eth_glue) != ESP_OK) {
            ESP_LOGE(TAG, "Fallo esp_netif_attach para Ethernet");
            return false;
        }

        uint8_t mac_bytes[6] = {0};
        if (esp_eth_ioctl(m_eth_handle, ETH_CMD_G_MAC_ADDR, mac_bytes) == ESP_OK ||
            esp_read_mac(mac_bytes, ESP_MAC_ETH) == ESP_OK) {
            char macStr[20];
            std::snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X",
                          mac_bytes[0], mac_bytes[1], mac_bytes[2],
                          mac_bytes[3], mac_bytes[4], mac_bytes[5]);
            m_eth_mac = macStr;
        }

        esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, &eth_event_handler, this);
        esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, &eth_event_handler, this);
        esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_LOST_IP, &eth_event_handler, this);

        ESP_LOGI(TAG, "Driver Ethernet IP101 instalado (MAC %s)", m_eth_mac.c_str());
        return true;
    }

    void applyEthIpMode() {
        if (!m_eth_netif) return;
        if (m_eth_use_static && !m_eth_static_ip.empty()) {
            esp_netif_dhcpc_stop(m_eth_netif);

            esp_netif_ip_info_t ip_info;
            std::memset(&ip_info, 0, sizeof(ip_info));
            ip_info.ip.addr = esp_ip4addr_aton(m_eth_static_ip.c_str());
            ip_info.gw.addr = esp_ip4addr_aton(m_eth_static_gw.c_str());
            ip_info.netmask.addr = esp_ip4addr_aton(m_eth_static_mask.empty() ? "255.255.255.0" : m_eth_static_mask.c_str());
            esp_netif_set_ip_info(m_eth_netif, &ip_info);

            if (!m_eth_static_dns.empty()) {
                esp_netif_dns_info_t dns_info;
                std::memset(&dns_info, 0, sizeof(dns_info));
                dns_info.ip.u_addr.ip4.addr = esp_ip4addr_aton(m_eth_static_dns.c_str());
                dns_info.ip.type = ESP_IPADDR_TYPE_V4;
                esp_netif_set_dns_info(m_eth_netif, ESP_NETIF_DNS_MAIN, &dns_info);
            }
        } else {
            esp_netif_dhcpc_start(m_eth_netif);
        }
    }

    struct EthCtrlArgs {
        P4NetworkAdapter* self;
        bool start;
    };

    void spawnEthControlTask(bool start) {
        if (m_eth_busy.exchange(true)) {
            ESP_LOGW(TAG, "Operacion Ethernet en curso, ignorando solicitud duplicada");
            return;
        }
        auto* args = new EthCtrlArgs{this, start};
        if (xTaskCreate([](void* p) {
            auto* a = static_cast<EthCtrlArgs*>(p);
            if (a && a->self && a->self->m_eth_handle) {
                esp_err_t err = a->start
                    ? esp_eth_start(a->self->m_eth_handle)
                    : esp_eth_stop(a->self->m_eth_handle);
                if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
                    ESP_LOGW(TAG, "eth_ctrl_task (%s): %s",
                             a->start ? "start" : "stop", esp_err_to_name(err));
                }
            }
            if (a && a->self) {
                a->self->m_eth_busy.store(false);
            }
            delete a;
            vTaskDelete(nullptr);
        }, "eth_ctrl_task", 4096, args, 5, nullptr) != pdPASS) {
            m_eth_busy.store(false);
            delete args;
        }
    }

    static void eth_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
        auto* self = static_cast<P4NetworkAdapter*>(arg);
        if (!self) return;

        if (event_base == ETH_EVENT) {
            switch (event_id) {
                case ETHERNET_EVENT_CONNECTED:
                    self->m_eth_link_up = true;
                    ESP_LOGI(TAG, "Ethernet link UP");
                    if (self->m_eth_use_static && self->m_eth_netif) {
                        esp_netif_ip_info_t ip_info;
                        if (esp_netif_get_ip_info(self->m_eth_netif, &ip_info) == ESP_OK && ip_info.ip.addr != 0) {
                            char buf[IP4ADDR_STRLEN_MAX];
                            esp_ip4addr_ntoa(&ip_info.ip, buf, sizeof(buf));
                            self->m_eth_ip = buf;
                            self->m_eth_status = network::NetStatus::Connected;
                        } else {
                            self->m_eth_status = network::NetStatus::Connecting;
                        }
                    } else {
                        self->m_eth_status = network::NetStatus::Connecting;
                    }
                    network::notifyStateChanged();
                    break;
                case ETHERNET_EVENT_DISCONNECTED:
                case ETHERNET_EVENT_STOP:
                    self->m_eth_link_up = false;
                    self->m_eth_status = network::NetStatus::Disconnected;
                    self->m_eth_ip = "0.0.0.0";
                    ESP_LOGI(TAG, "Ethernet link DOWN");
                    network::notifyStateChanged();
                    break;
                default:
                    break;
            }
        } else if (event_base == IP_EVENT) {
            if (event_id == IP_EVENT_ETH_GOT_IP) {
                auto* event = static_cast<ip_event_got_ip_t*>(event_data);
                char buf[IP4ADDR_STRLEN_MAX];
                esp_ip4addr_ntoa(&event->ip_info.ip, buf, sizeof(buf));
                self->m_eth_ip = buf;
                esp_ip4addr_ntoa(&event->ip_info.netmask, buf, sizeof(buf));
                self->m_eth_subnet = buf;
                esp_ip4addr_ntoa(&event->ip_info.gw, buf, sizeof(buf));
                self->m_eth_gw = buf;
                if (self->m_eth_netif) {
                    esp_netif_dns_info_t dns_info;
                    if (esp_netif_get_dns_info(self->m_eth_netif, ESP_NETIF_DNS_MAIN, &dns_info) == ESP_OK &&
                        dns_info.ip.u_addr.ip4.addr != 0) {
                        esp_ip4addr_ntoa(&dns_info.ip.u_addr.ip4, buf, sizeof(buf));
                        self->m_eth_dns = buf;
                    }
                }
                self->m_eth_status = network::NetStatus::Connected;
                ESP_LOGI(TAG, "Ethernet conectado con exito. IP: %s", self->m_eth_ip.c_str());
                network::notifyStateChanged();
            } else if (event_id == IP_EVENT_ETH_LOST_IP) {
                self->m_eth_ip = "0.0.0.0";
                self->m_eth_status = self->m_eth_link_up
                    ? network::NetStatus::Connecting
                    : network::NetStatus::Disconnected;
                network::notifyStateChanged();
            }
        }
    }

    static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
        auto* self = static_cast<P4NetworkAdapter*>(arg);
        if (!self) return;

        if (event_base == WIFI_EVENT) {
            switch (event_id) {
                case WIFI_EVENT_STA_START:
                    ESP_LOGI(TAG, "WiFi Station iniciada");
                    break;
                case WIFI_EVENT_STA_CONNECTED:
                    ESP_LOGI(TAG, "WiFi conectado al AP, esperando IP...");
                    self->m_wifi_status = network::NetStatus::Connecting;
                    network::notifyStateChanged();
                    break;
                case WIFI_EVENT_STA_DISCONNECTED:
                    ESP_LOGW(TAG, "WiFi desconectado");
                    self->m_wifi_status = network::NetStatus::Disconnected;
                    self->m_wifi_ip = "0.0.0.0";
                    self->m_rssi = -127;
                    network::notifyStateChanged();
                    break;
                default:
                    break;
            }
        } else if (event_base == IP_EVENT) {
            if (event_id == IP_EVENT_STA_GOT_IP) {
                ip_event_got_ip_t* event = (ip_event_got_ip_t*)event_data;
                char ip_str[IP4ADDR_STRLEN_MAX];
                esp_ip4addr_ntoa(&event->ip_info.ip, ip_str, sizeof(ip_str));
                self->m_wifi_ip = ip_str;
                self->m_wifi_status = network::NetStatus::Connected;
                ESP_LOGI(TAG, "WiFi conectado con éxito. Dirección IP: %s", self->m_wifi_ip.c_str());
                network::notifyStateChanged();
            }
        }
    }

    network::NetStatus m_wifi_status = network::NetStatus::Disconnected;
    std::string m_wifi_ip = "0.0.0.0";
    mutable int8_t m_rssi = -127;
    esp_netif_t* m_sta_netif = nullptr;
    bool m_wifi_initialized = false;
    bool m_netif_stack_ready = false;

    esp_eth_handle_t m_eth_handle = nullptr;
    esp_netif_t* m_eth_netif = nullptr;
    esp_eth_netif_glue_handle_t m_eth_glue = nullptr;
    bool m_eth_enabled = false;
    bool m_eth_link_up = false;
    bool m_eth_use_static = false;
    network::NetStatus m_eth_status = network::NetStatus::Disconnected;
    std::string m_eth_ip = "0.0.0.0";
    std::string m_eth_subnet = "0.0.0.0";
    std::string m_eth_gw = "0.0.0.0";
    std::string m_eth_dns = "0.0.0.0";
    std::string m_eth_mac = "00:00:00:00:00:00";
    std::string m_eth_static_ip;
    std::string m_eth_static_gw;
    std::string m_eth_static_mask = "255.255.255.0";
    std::string m_eth_static_dns;
    std::atomic<bool> m_eth_busy{false};
};

static P4NetworkAdapter s_p4NetworkAdapter;

void initNetworkAdapterP4() {
    network::setNetworkAdapter(&s_p4NetworkAdapter);
    ESP_LOGI(TAG, "P4 Network Adapter (ESP-Hosted) inicializado e inyectado.");
}

} // namespace bsp
} // namespace cbdos
