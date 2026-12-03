#include "cbdos/network.hpp"
#include <atomic>

namespace cbdos {
namespace network {

static INetworkAdapter* s_networkAdapter = nullptr;
static std::atomic<uint32_t> s_stateSeq{1};

void setNetworkAdapter(INetworkAdapter* adapter) {
    s_networkAdapter = adapter;
}

INetworkAdapter* getNetworkAdapter() {
    return s_networkAdapter;
}

bool init() {
    if (s_networkAdapter) {
        return s_networkAdapter->init();
    }
    return false;
}

bool connectWifi(const char* ssid, const char* password) {
    if (s_networkAdapter) {
        return s_networkAdapter->connectWifi(ssid, password);
    }
    return false;
}

bool connectWifiStatic(const char* ssid, const char* password, const char* ip, const char* gateway, const char* subnet, const char* dns) {
    if (s_networkAdapter) {
        return s_networkAdapter->connectWifiStatic(ssid, password, ip, gateway, subnet, dns);
    }
    return false;
}

void disconnectWifi() {
    if (s_networkAdapter) {
        s_networkAdapter->disconnectWifi();
    }
}

NetStatus getStatus() {
    if (s_networkAdapter) {
        return s_networkAdapter->getStatus();
    }
    return NetStatus::Disconnected;
}

bool isConnected() {
    if (s_networkAdapter) {
        return s_networkAdapter->isConnected();
    }
    return false;
}

std::string getIpAddress() {
    if (s_networkAdapter) {
        return s_networkAdapter->getIpAddress();
    }
    return "0.0.0.0";
}

int8_t getRssi() {
    if (s_networkAdapter) {
        return s_networkAdapter->getRssi();
    }
    return -127;
}

bool isWifiConnected() {
    if (s_networkAdapter) {
        return s_networkAdapter->isWifiConnected();
    }
    return false;
}

bool hasEthernet() {
    if (s_networkAdapter) {
        return s_networkAdapter->hasEthernet();
    }
    return false;
}

bool setEthernetEnabled(bool enable) {
    if (s_networkAdapter) {
        return s_networkAdapter->setEthernetEnabled(enable);
    }
    return false;
}

bool configureEthernetStatic(const char* ip, const char* gateway, const char* subnet, const char* dns) {
    if (s_networkAdapter) {
        return s_networkAdapter->configureEthernetStatic(ip, gateway, subnet, dns);
    }
    return false;
}

bool configureEthernetDhcp() {
    if (s_networkAdapter) {
        return s_networkAdapter->configureEthernetDhcp();
    }
    return false;
}

EthernetInfo getEthernetInfo() {
    if (s_networkAdapter) {
        return s_networkAdapter->getEthernetInfo();
    }
    return EthernetInfo{};
}

void notifyStateChanged() {
    s_stateSeq.fetch_add(1, std::memory_order_release);
}

uint32_t getStateSequence() {
    return s_stateSeq.load(std::memory_order_acquire);
}

} // namespace network
} // namespace cbdos
