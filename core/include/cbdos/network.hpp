#pragma once
#include <cstdint>
#include <string>

namespace cbdos {
namespace network {

enum class NetStatus {
    Disconnected,
    Connecting,
    Connected,
    Error
};

struct EthernetInfo {
    bool supported = false;
    bool enabled = false;
    bool linkUp = false;
    NetStatus status = NetStatus::Disconnected;
    std::string ip = "0.0.0.0";
    std::string subnet = "0.0.0.0";
    std::string gateway = "0.0.0.0";
    std::string dns = "0.0.0.0";
    std::string mac = "00:00:00:00:00:00";
};

class INetworkAdapter {
public:
    virtual ~INetworkAdapter() = default;

    virtual bool init() = 0;
    virtual bool connectWifi(const char* ssid, const char* password) = 0;
    virtual bool connectWifiStatic(const char* ssid, const char* password, const char* ip, const char* gateway, const char* subnet = "255.255.255.0", const char* dns = nullptr) = 0;
    virtual void disconnectWifi() = 0;
    virtual NetStatus getStatus() const = 0;
    virtual bool isConnected() const = 0;
    virtual std::string getIpAddress() const = 0;
    virtual int8_t getRssi() const = 0;

    virtual bool isWifiConnected() const { return isConnected(); }
    virtual bool hasEthernet() const { return false; }
    virtual bool setEthernetEnabled(bool enable) { (void)enable; return false; }
    virtual bool configureEthernetStatic(const char* ip, const char* gateway, const char* subnet = "255.255.255.0", const char* dns = nullptr) {
        (void)ip; (void)gateway; (void)subnet; (void)dns;
        return false;
    }
    virtual bool configureEthernetDhcp() { return false; }
    virtual EthernetInfo getEthernetInfo() const { return EthernetInfo{}; }
};

void setNetworkAdapter(INetworkAdapter* adapter);
INetworkAdapter* getNetworkAdapter();

bool init();
bool connectWifi(const char* ssid, const char* password);
bool connectWifiStatic(const char* ssid, const char* password, const char* ip, const char* gateway, const char* subnet = "255.255.255.0", const char* dns = nullptr);
void disconnectWifi();
NetStatus getStatus();
bool isConnected();
bool isWifiConnected();
std::string getIpAddress();
int8_t getRssi();

bool hasEthernet();
bool setEthernetEnabled(bool enable);
bool configureEthernetStatic(const char* ip, const char* gateway, const char* subnet = "255.255.255.0", const char* dns = nullptr);
bool configureEthernetDhcp();
EthernetInfo getEthernetInfo();
void notifyStateChanged();
uint32_t getStateSequence();

} // namespace network
} // namespace cbdos
