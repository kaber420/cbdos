#include "cbdos/ServiceManager.hpp"
#include "../services/security/BleShieldService.hpp"
#include "../services/security/WifiShieldService.hpp"
#include <cstring>

namespace cbdos {

ServiceManager& ServiceManager::instance() {
    static ServiceManager inst;
    return inst;
}

ServiceEntry* ServiceManager::findEntry(const char* name) {
    if (!name) return nullptr;
    for (auto& entry : m_services) {
        if (entry.service && std::strcmp(entry.service->name(), name) == 0) {
            return &entry;
        }
    }
    return nullptr;
}

const ServiceEntry* ServiceManager::findEntry(const char* name) const {
    if (!name) return nullptr;
    for (const auto& entry : m_services) {
        if (entry.service && std::strcmp(entry.service->name(), name) == 0) {
            return &entry;
        }
    }
    return nullptr;
}

bool ServiceManager::registerService(IService* service, ServicePolicy defaultPolicy) {
    if (!service || !service->name()) return false;
    if (findEntry(service->name()) != nullptr) return false;

    m_services.push_back({service, defaultPolicy});
    markDirty();
    return true;
}

void ServiceManager::registerDefaultServices() {
    registerService(&cbdos::security::BleShieldService::getInstance(), ServicePolicy::OnDemand);
    registerService(&cbdos::security::WifiShieldService::getInstance(), ServicePolicy::OnDemand);
}

void ServiceManager::startAutoServices() {
    for (auto& entry : m_services) {
        if (entry.service && entry.policy == ServicePolicy::AutoStart && !entry.service->isRunning()) {
            if (entry.service->start()) {
                markDirty();
            }
        }
    }
}

bool ServiceManager::startService(const char* name, bool force) {
    auto* entry = findEntry(name);
    if (!entry || !entry->service) return false;
    if (!force && entry->policy == ServicePolicy::Disabled) return false;
    if (entry->service->isRunning()) return true;

    bool ok = entry->service->start();
    if (ok) markDirty();
    return ok;
}

bool ServiceManager::stopService(const char* name) {
    auto* entry = findEntry(name);
    if (!entry || !entry->service) return false;
    if (!entry->service->isRunning()) return true;

    entry->service->stop();
    markDirty();
    return true;
}

IService* ServiceManager::require(const char* name) {
    auto* entry = findEntry(name);
    if (!entry || !entry->service) return nullptr;
    if (entry->policy == ServicePolicy::Disabled) return nullptr;

    if (!entry->service->isRunning()) {
        if (!entry->service->start()) {
            return nullptr;
        }
        markDirty();
    }
    return entry->service;
}

void ServiceManager::stopNonEssentialServices() {
    bool changed = false;
    for (auto& entry : m_services) {
        if (entry.service && !entry.service->isEssential() && entry.service->isRunning()) {
            entry.service->stop();
            changed = true;
        }
    }
    if (changed) markDirty();
}

bool ServiceManager::setPolicy(const char* name, ServicePolicy policy) {
    auto* entry = findEntry(name);
    if (!entry) return false;
    if (entry->policy != policy) {
        entry->policy = policy;
        markDirty();
    }
    return true;
}

ServicePolicy ServiceManager::getPolicy(const char* name) const {
    const auto* entry = findEntry(name);
    return entry ? entry->policy : ServicePolicy::Disabled;
}

bool ServiceManager::consumeDirty() {
    return m_dirty.exchange(false, std::memory_order_acq_rel);
}

void ServiceManager::markDirty() {
    m_dirty.store(true, std::memory_order_release);
}

} // namespace cbdos
