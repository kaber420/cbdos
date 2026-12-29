#include "ShellLayoutManager.hpp"
#include "../lua/cJSON.h"
#include "cbdos/storage.hpp"
#include "cbdos/system.hpp"
#include <algorithm>
#include <cstdlib>

namespace cbdos {
namespace ui {

static const char* TAG = "ShellLayout";

ShellLayoutManager& ShellLayoutManager::getInstance() {
    static ShellLayoutManager instance;
    return instance;
}

void ShellLayoutManager::applyDefaults() {
    m_dashboardApps = {
        "files",
        "terminal",
        "browser",
        "utilities",
        "radio",
        "config"
    };
    m_railEntries = {
        RAIL_SYS_HOME,
        RAIL_SYS_APPS,
        RAIL_SYS_SETTINGS
    };
}

void ShellLayoutManager::load() {
    if (m_loaded) return;
    m_loaded = true;

    applyDefaults();

    if (!cbdos::storage::fileExists(CONFIG_PATH)) {
        cbdos::system::log(cbdos::system::LogLevel::Info, TAG,
            "shell_layout.json no encontrado, usando defaults limpios");
        return;
    }

    std::string raw = cbdos::storage::readFile(CONFIG_PATH);
    if (raw.empty()) {
        return;
    }

    cJSON* root = cJSON_Parse(raw.c_str());
    if (!root || !cJSON_IsObject(root)) {
        if (root) cJSON_Delete(root);
        cbdos::system::log(cbdos::system::LogLevel::Warn, TAG,
            "shell_layout.json invalido, conservando defaults");
        return;
    }

    cJSON* dashArr = cJSON_GetObjectItem(root, "dashboard");
    if (dashArr && cJSON_IsArray(dashArr)) {
        m_dashboardApps.clear();
        int count = cJSON_GetArraySize(dashArr);
        for (int i = 0; i < count; ++i) {
            cJSON* item = cJSON_GetArrayItem(dashArr, i);
            if (item && cJSON_IsString(item) && item->valuestring && item->valuestring[0]) {
                std::string id(item->valuestring);
                if (!isInDashboard(id)) {
                    m_dashboardApps.push_back(std::move(id));
                }
            }
        }
    }

    cJSON* railArr = cJSON_GetObjectItem(root, "rail");
    if (railArr && cJSON_IsArray(railArr)) {
        std::vector<std::string> parsedRail;
        int count = cJSON_GetArraySize(railArr);
        for (int i = 0; i < count; ++i) {
            cJSON* item = cJSON_GetArrayItem(railArr, i);
            if (item && cJSON_IsString(item) && item->valuestring && item->valuestring[0]) {
                std::string id(item->valuestring);
                if (std::find(parsedRail.begin(), parsedRail.end(), id) == parsedRail.end()) {
                    parsedRail.push_back(std::move(id));
                }
            }
        }
        if (!parsedRail.empty()) {
            m_railEntries = std::move(parsedRail);
        }
    }

    cJSON_Delete(root);
}

bool ShellLayoutManager::save() {
    cJSON* root = cJSON_CreateObject();
    if (!root) return false;

    cJSON_AddNumberToObject(root, "version", 1);

    cJSON* dashArr = cJSON_CreateArray();
    for (const auto& id : m_dashboardApps) {
        cJSON_AddItemToArray(dashArr, cJSON_CreateString(id.c_str()));
    }
    cJSON_AddItemToObject(root, "dashboard", dashArr);

    cJSON* railArr = cJSON_CreateArray();
    for (const auto& id : m_railEntries) {
        cJSON_AddItemToArray(railArr, cJSON_CreateString(id.c_str()));
    }
    cJSON_AddItemToObject(root, "rail", railArr);

    char* printed = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!printed) return false;

    std::string payload(printed);
    std::free(printed);

    bool ok = cbdos::storage::writeFile(CONFIG_PATH, payload);
    if (!ok) {
        cbdos::system::log(cbdos::system::LogLevel::Warn, TAG,
            "No se pudo persistir %s", CONFIG_PATH);
    }
    return ok;
}

void ShellLayoutManager::resetDefaults() {
    m_loaded = true;
    applyDefaults();
    save();
    notifyChanged();
}

const std::vector<std::string>& ShellLayoutManager::getDashboardApps() const {
    return m_dashboardApps;
}

const std::vector<std::string>& ShellLayoutManager::getRailEntries() const {
    return m_railEntries;
}

bool ShellLayoutManager::isInDashboard(const std::string& appId) const {
    return std::find(m_dashboardApps.begin(), m_dashboardApps.end(), appId) != m_dashboardApps.end();
}

bool ShellLayoutManager::toggleDashboardApp(const std::string& appId) {
    if (!m_loaded) load();
    auto it = std::find(m_dashboardApps.begin(), m_dashboardApps.end(), appId);
    bool added = false;
    if (it != m_dashboardApps.end()) {
        m_dashboardApps.erase(it);
        added = false;
    } else {
        m_dashboardApps.push_back(appId);
        added = true;
    }
    save();
    notifyChanged();
    return added;
}

bool ShellLayoutManager::moveDashboardApp(const std::string& appId, int delta) {
    if (!m_loaded) load();
    auto it = std::find(m_dashboardApps.begin(), m_dashboardApps.end(), appId);
    if (it == m_dashboardApps.end() || delta == 0) return false;

    int idx = static_cast<int>(it - m_dashboardApps.begin());
    int target = idx + (delta < 0 ? -1 : 1);
    if (target < 0 || target >= static_cast<int>(m_dashboardApps.size())) return false;

    std::swap(m_dashboardApps[idx], m_dashboardApps[target]);
    save();
    notifyChanged();
    return true;
}

bool ShellLayoutManager::isInRail(const std::string& entryId) const {
    return std::find(m_railEntries.begin(), m_railEntries.end(), entryId) != m_railEntries.end();
}

bool ShellLayoutManager::toggleRailEntry(const std::string& entryId) {
    if (!m_loaded) load();
    auto it = std::find(m_railEntries.begin(), m_railEntries.end(), entryId);
    bool added = false;
    if (it != m_railEntries.end()) {
        // Evitar dejar el rail completamente vacío
        if (m_railEntries.size() <= 1) {
            return true;
        }
        m_railEntries.erase(it);
        added = false;
    } else {
        m_railEntries.push_back(entryId);
        added = true;
    }
    save();
    notifyChanged();
    return added;
}

bool ShellLayoutManager::moveRailEntry(const std::string& entryId, int delta) {
    if (!m_loaded) load();
    auto it = std::find(m_railEntries.begin(), m_railEntries.end(), entryId);
    if (it == m_railEntries.end() || delta == 0) return false;

    int idx = static_cast<int>(it - m_railEntries.begin());
    int target = idx + (delta < 0 ? -1 : 1);
    if (target < 0 || target >= static_cast<int>(m_railEntries.size())) return false;

    std::swap(m_railEntries[idx], m_railEntries[target]);
    save();
    notifyChanged();
    return true;
}

void ShellLayoutManager::registerChangeCallback(ChangeCallback cb) {
    if (cb) {
        m_callbacks.push_back(std::move(cb));
    }
}

void ShellLayoutManager::notifyChanged() {
    for (auto& cb : m_callbacks) {
        if (cb) cb();
    }
}

} // namespace ui
} // namespace cbdos
