#pragma once

#include <functional>
#include <string>
#include <vector>

namespace cbdos {
namespace ui {

/**
 * @brief Gestor desacoplado de la configuración del Shell (Dashboard + Rail Lateral).
 *
 * Persiste en filesystem (/spiffs/shell_layout.json), sin usar NVS, permitiendo
 * adaptar CBDos a múltiples perfiles/usos sin recompilar ni hardcodear layouts.
 */
class ShellLayoutManager {
public:
    using ChangeCallback = std::function<void()>;

    static constexpr const char* CONFIG_PATH = "/spiffs/shell_layout.json";
    static constexpr const char* RAIL_SYS_HOME = "sys:home";
    static constexpr const char* RAIL_SYS_APPS = "sys:apps";
    static constexpr const char* RAIL_SYS_SETTINGS = "sys:settings";

    static ShellLayoutManager& getInstance();

    void load();
    bool save();
    void resetDefaults();

    const std::vector<std::string>& getDashboardApps() const;
    const std::vector<std::string>& getRailEntries() const;

    bool isInDashboard(const std::string& appId) const;
    bool toggleDashboardApp(const std::string& appId);
    bool moveDashboardApp(const std::string& appId, int delta);

    bool isInRail(const std::string& entryId) const;
    bool toggleRailEntry(const std::string& entryId);
    bool moveRailEntry(const std::string& entryId, int delta);

    void registerChangeCallback(ChangeCallback cb);

private:
    ShellLayoutManager() = default;
    ~ShellLayoutManager() = default;
    ShellLayoutManager(const ShellLayoutManager&) = delete;
    ShellLayoutManager& operator=(const ShellLayoutManager&) = delete;

    void applyDefaults();
    void notifyChanged();

    bool m_loaded = false;
    std::vector<std::string> m_dashboardApps;
    std::vector<std::string> m_railEntries;
    std::vector<ChangeCallback> m_callbacks;
};

} // namespace ui
} // namespace cbdos
