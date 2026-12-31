#include "cbdos/permissions.hpp"
#include "cbdos/persistence.hpp"
#include "cbdos/system.hpp"
#include "cJSON.h"
#include <algorithm>
#include <cstdio>

namespace cbdos {
namespace permissions {

static const char* TAG = "PermissionMgr";
static const char* NVS_NS = "cbdos_perm";

const char* capabilityKey(Capability cap) {
    switch (cap) {
        case Capability::Camera:     return "cam";
        case Capability::Microphone: return "mic";
        case Capability::Hid:        return "hid";
        case Capability::Network:    return "net";
        case Capability::Jp1:        return "jp1";
        default:                     return "unk";
    }
}

const char* capabilityName(Capability cap, bool isEn) {
    switch (cap) {
        case Capability::Camera:     return isEn ? "Camera" : "Camara";
        case Capability::Microphone: return isEn ? "Microphone" : "Microfono";
        case Capability::Hid:        return "HID";
        case Capability::Network:    return isEn ? "Network" : "Red";
        case Capability::Jp1:        return "JP1";
        default:                     return isEn ? "Unknown" : "Desconocido";
    }
}

PermissionManager& PermissionManager::getInstance() {
    static PermissionManager instance;
    return instance;
}

PermissionManager::PermissionManager() {
    for (size_t i = 0; i < CAP_COUNT; ++i) {
        m_globalPolicies[i] = GlobalPolicy::AskEveryTime;
    }
}

size_t PermissionManager::capIndex(Capability cap) {
    size_t idx = static_cast<size_t>(cap);
    return (idx < CAP_COUNT) ? idx : 0;
}

void PermissionManager::init() {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto* backend = cbdos::persistence::getBackend();
    if (!backend || !backend->begin(NVS_NS, true)) {
        cbdos::system::log(cbdos::system::LogLevel::Warn, TAG,
                           "Backend de persistencia no disponible; usando politicas AskEveryTime");
        return;
    }

    char keyBuf[24];
    for (size_t i = 0; i < CAP_COUNT; ++i) {
        Capability cap = static_cast<Capability>(i);
        const char* ck = capabilityKey(cap);

        snprintf(keyBuf, sizeof(keyBuf), "gp_%s", ck);
        uint8_t rawPol = backend->getUChar(keyBuf, static_cast<uint8_t>(GlobalPolicy::AskEveryTime));
        if (rawPol > static_cast<uint8_t>(GlobalPolicy::Blocked)) {
            rawPol = static_cast<uint8_t>(GlobalPolicy::AskEveryTime);
        }
        m_globalPolicies[i] = static_cast<GlobalPolicy>(rawPol);

        snprintf(keyBuf, sizeof(keyBuf), "rules_%s", ck);
        std::string json = backend->getString(keyBuf, "");
        loadRulesLocked(cap, json);
    }

    backend->end();
    cbdos::system::log(cbdos::system::LogLevel::Info, TAG, "PermissionManager inicializado");
}

void PermissionManager::loadRulesLocked(Capability cap, const std::string& json) {
    size_t idx = capIndex(cap);
    m_rules[idx].clear();
    if (json.empty()) return;

    cJSON* root = cJSON_Parse(json.c_str());
    if (!root || !cJSON_IsArray(root)) {
        if (root) cJSON_Delete(root);
        return;
    }

    cJSON* item = nullptr;
    cJSON_ArrayForEach(item, root) {
        if (m_rules[idx].size() >= MAX_RULES_PER_CAP) break;
        if (!cJSON_IsObject(item)) continue;

        cJSON* jId = cJSON_GetObjectItem(item, "i");
        cJSON* jName = cJSON_GetObjectItem(item, "n");
        cJSON* jRule = cJSON_GetObjectItem(item, "r");
        if (!jId || !cJSON_IsString(jId) || !jId->valuestring || jId->valuestring[0] == '\0') {
            continue;
        }

        uint8_t rawRule = 0;
        if (jRule && cJSON_IsNumber(jRule)) {
            int val = jRule->valueint;
            if (val >= 0 && val <= static_cast<int>(AppRule::Deny)) {
                rawRule = static_cast<uint8_t>(val);
            }
        }

        AppRuleEntry entry;
        entry.appId = jId->valuestring;
        entry.appName = (jName && cJSON_IsString(jName) && jName->valuestring)
                            ? jName->valuestring
                            : entry.appId;
        entry.rule = static_cast<AppRule>(rawRule);
        m_rules[idx].push_back(std::move(entry));
    }

    cJSON_Delete(root);
}

void PermissionManager::saveGlobalPolicyLocked(Capability cap, GlobalPolicy policy) {
    auto* backend = cbdos::persistence::getBackend();
    if (!backend || !backend->begin(NVS_NS, false)) return;

    char keyBuf[24];
    snprintf(keyBuf, sizeof(keyBuf), "gp_%s", capabilityKey(cap));
    backend->setUChar(keyBuf, static_cast<uint8_t>(policy));
    backend->end();
}

void PermissionManager::saveRulesLocked(Capability cap) {
    auto* backend = cbdos::persistence::getBackend();
    if (!backend || !backend->begin(NVS_NS, false)) return;

    size_t idx = capIndex(cap);
    char keyBuf[24];
    snprintf(keyBuf, sizeof(keyBuf), "rules_%s", capabilityKey(cap));

    if (m_rules[idx].empty()) {
        backend->remove(keyBuf);
        backend->end();
        return;
    }

    cJSON* arr = cJSON_CreateArray();
    if (!arr) {
        backend->end();
        return;
    }

    for (const auto& entry : m_rules[idx]) {
        cJSON* obj = cJSON_CreateObject();
        if (!obj) continue;
        cJSON_AddStringToObject(obj, "i", entry.appId.c_str());
        cJSON_AddStringToObject(obj, "n", entry.appName.c_str());
        cJSON_AddNumberToObject(obj, "r", static_cast<int>(entry.rule));
        cJSON_AddItemToArray(arr, obj);
    }

    char* printed = cJSON_PrintUnformatted(arr);
    if (printed) {
        backend->setString(keyBuf, std::string(printed));
        cJSON_free(printed);
    }
    cJSON_Delete(arr);
    backend->end();
}

void PermissionManager::setPromptHandler(PromptHandler handler) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_promptHandler = std::move(handler);
}

GlobalPolicy PermissionManager::getGlobalPolicy(Capability cap) const {
    if (static_cast<size_t>(cap) >= CAP_COUNT) return GlobalPolicy::Blocked;
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_globalPolicies[capIndex(cap)];
}

void PermissionManager::setGlobalPolicy(Capability cap, GlobalPolicy policy) {
    if (static_cast<size_t>(cap) >= CAP_COUNT) return;

    std::vector<std::function<void()>> toRevoke;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        size_t idx = capIndex(cap);
        m_globalPolicies[idx] = policy;
        saveGlobalPolicyLocked(cap, policy);

        if (policy == GlobalPolicy::Blocked) {
            for (auto it = m_activeUsages.begin(); it != m_activeUsages.end(); ) {
                if (it->capability == cap) {
                    if (it->onRevoke) toRevoke.push_back(std::move(it->onRevoke));
                    it = m_activeUsages.erase(it);
                } else {
                    ++it;
                }
            }
            if (!toRevoke.empty()) {
                m_privacyDirty.store(true);
            }
        }
    }

    for (auto& cb : toRevoke) {
        if (cb) cb();
    }
}

AppRule PermissionManager::getAppRule(Capability cap, const std::string& appId) const {
    if (static_cast<size_t>(cap) >= CAP_COUNT || appId.empty()) return AppRule::Ask;
    std::lock_guard<std::mutex> lock(m_mutex);
    const auto& vec = m_rules[capIndex(cap)];
    for (const auto& entry : vec) {
        if (entry.appId == appId) {
            return entry.rule;
        }
    }
    return AppRule::Ask;
}

void PermissionManager::setAppRule(Capability cap, const std::string& appId,
                                   const std::string& appName, AppRule rule) {
    if (static_cast<size_t>(cap) >= CAP_COUNT || appId.empty()) return;

    std::lock_guard<std::mutex> lock(m_mutex);
    auto& vec = m_rules[capIndex(cap)];

    for (auto& entry : vec) {
        if (entry.appId == appId) {
            entry.rule = rule;
            if (!appName.empty()) entry.appName = appName;
            saveRulesLocked(cap);
            return;
        }
    }

    if (vec.size() >= MAX_RULES_PER_CAP) {
        vec.erase(vec.begin());
    }

    AppRuleEntry newEntry;
    newEntry.appId = appId;
    newEntry.appName = appName.empty() ? appId : appName;
    newEntry.rule = rule;
    vec.push_back(std::move(newEntry));
    saveRulesLocked(cap);
}

void PermissionManager::removeAppRule(Capability cap, const std::string& appId) {
    if (static_cast<size_t>(cap) >= CAP_COUNT || appId.empty()) return;

    std::lock_guard<std::mutex> lock(m_mutex);
    auto& vec = m_rules[capIndex(cap)];
    auto it = std::remove_if(vec.begin(), vec.end(),
                             [&appId](const AppRuleEntry& e) { return e.appId == appId; });
    if (it != vec.end()) {
        vec.erase(it, vec.end());
        saveRulesLocked(cap);
    }
}

std::vector<AppRuleEntry> PermissionManager::getAppRules(Capability cap) const {
    if (static_cast<size_t>(cap) >= CAP_COUNT) return {};
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_rules[capIndex(cap)];
}

void PermissionManager::requestAccess(const PermissionRequest& req,
                                      std::function<void(GrantResult)> onResult) {
    if (!onResult) return;

    if (static_cast<size_t>(req.capability) >= CAP_COUNT) {
        onResult(GrantResult::BlockedByPolicy);
        return;
    }

    PromptHandler handler;
    bool allowRemember = false;
    bool hasImmediateResult = false;
    GrantResult immediateResult = GrantResult::Denied;

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        GlobalPolicy pol = m_globalPolicies[capIndex(req.capability)];

        if (pol == GlobalPolicy::Blocked) {
            immediateResult = GrantResult::BlockedByPolicy;
            hasImmediateResult = true;
        } else if (req.origin == CallerOrigin::SystemNative && pol == GlobalPolicy::PerApp) {
            const auto& vec = m_rules[capIndex(req.capability)];
            for (const auto& entry : vec) {
                if (entry.appId == req.appId) {
                    if (entry.rule == AppRule::Allow) {
                        immediateResult = GrantResult::Allowed;
                        hasImmediateResult = true;
                    } else if (entry.rule == AppRule::Deny) {
                        immediateResult = GrantResult::Denied;
                        hasImmediateResult = true;
                    }
                    break;
                }
            }
            if (!hasImmediateResult) {
                allowRemember = true;
            }
        }

        if (!hasImmediateResult) {
            // Zero-Trust: LuaScript y External siempre requieren confirmación por sesión
            handler = m_promptHandler;
        }
    }

    if (hasImmediateResult) {
        onResult(immediateResult);
        return;
    }

    if (!handler) {
        cbdos::system::log(cbdos::system::LogLevel::Warn, TAG,
                           "Sin PromptHandler registrado; denegando acceso (fail-closed) a %s",
                           capabilityKey(req.capability));
        onResult(GrantResult::Denied);
        return;
    }

    handler(req, allowRemember, std::move(onResult));
}

uint32_t PermissionManager::beginActiveUsage(Capability cap, const std::string& appName,
                                             std::function<void()> onRevoke) {
    if (static_cast<size_t>(cap) >= CAP_COUNT) return 0;

    uint32_t token = 0;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        token = m_nextToken++;
        if (token == 0) token = m_nextToken++;

        ActiveUsageEntry entry;
        entry.token = token;
        entry.capability = cap;
        entry.appName = appName.empty() ? "App" : appName;
        entry.onRevoke = std::move(onRevoke);
        m_activeUsages.push_back(std::move(entry));
        m_privacyDirty.store(true);
    }
    return token;
}

void PermissionManager::endActiveUsage(uint32_t token) {
    if (token == 0) return;

    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = std::find_if(m_activeUsages.begin(), m_activeUsages.end(),
                           [token](const ActiveUsageEntry& e) { return e.token == token; });
    if (it != m_activeUsages.end()) {
        m_activeUsages.erase(it);
        m_privacyDirty.store(true);
    }
}

void PermissionManager::revokeActive(Capability cap) {
    std::vector<std::function<void()>> toRevoke;
    bool removed = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto it = m_activeUsages.begin(); it != m_activeUsages.end(); ) {
            if (it->capability == cap) {
                removed = true;
                if (it->onRevoke) toRevoke.push_back(std::move(it->onRevoke));
                it = m_activeUsages.erase(it);
            } else {
                ++it;
            }
        }
        if (removed) {
            m_privacyDirty.store(true);
        }
    }

    for (auto& cb : toRevoke) {
        if (cb) cb();
    }
}

void PermissionManager::revokeAllActive() {
    std::vector<std::function<void()>> toRevoke;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto& entry : m_activeUsages) {
            if (entry.onRevoke) toRevoke.push_back(std::move(entry.onRevoke));
        }
        m_activeUsages.clear();
        m_privacyDirty.store(true);
    }

    for (auto& cb : toRevoke) {
        if (cb) cb();
    }
}

bool PermissionManager::isCapabilityInUse(Capability cap) const {
    if (static_cast<size_t>(cap) >= CAP_COUNT) return false;
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& entry : m_activeUsages) {
        if (entry.capability == cap) return true;
    }
    return false;
}

std::string PermissionManager::getActiveAppName(Capability cap) const {
    if (static_cast<size_t>(cap) >= CAP_COUNT) return "";
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto it = m_activeUsages.rbegin(); it != m_activeUsages.rend(); ++it) {
        if (it->capability == cap) return it->appName;
    }
    return "";
}

std::vector<ActiveUsageInfo> PermissionManager::getActiveUsages() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<ActiveUsageInfo> out;
    out.reserve(m_activeUsages.size());
    for (const auto& entry : m_activeUsages) {
        ActiveUsageInfo info;
        info.token = entry.token;
        info.capability = entry.capability;
        info.appName = entry.appName;
        out.push_back(std::move(info));
    }
    return out;
}

bool PermissionManager::consumePrivacyDirty() {
    return m_privacyDirty.exchange(false);
}

} // namespace permissions
} // namespace cbdos
