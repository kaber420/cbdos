#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace cbdos {
namespace permissions {

enum class Capability : uint8_t {
    Camera = 0,
    Microphone = 1,
    Hid = 2,
    Network = 3,
    Jp1 = 4,
    Count
};

enum class GlobalPolicy : uint8_t {
    AskEveryTime = 0,  // Por defecto: siempre pregunta
    PerApp = 1,        // Permite reglas Allow/Ask/Deny solo para SystemNative
    Blocked = 2        // Kill-switch global inmediato
};

enum class AppRule : uint8_t {
    Ask = 0,
    Allow = 1,
    Deny = 2
};

enum class CallerOrigin : uint8_t {
    SystemNative = 0,
    LuaScript = 1,
    External = 2
};

enum class GrantResult : uint8_t {
    Allowed = 0,
    Denied = 1,
    BlockedByPolicy = 2,
    Busy = 3
};

struct PermissionRequest {
    Capability capability = Capability::Camera;
    std::string appId;        // ej. "kerberos", "lua:scanner"
    std::string appName;      // ej. "Kerberos 2FA"
    CallerOrigin origin = CallerOrigin::SystemNative;
    std::string purpose;      // motivo en texto plano mostrado al usuario
    std::string scopeLabel;   // ej. "Solo lectura QR", "Acceso a imagen"
};

struct AppRuleEntry {
    std::string appId;
    std::string appName;
    AppRule rule = AppRule::Ask;
};

struct ActiveUsageInfo {
    uint32_t token = 0;
    Capability capability = Capability::Camera;
    std::string appName;
};

const char* capabilityKey(Capability cap);
const char* capabilityName(Capability cap, bool isEn);

class PermissionManager {
public:
    static constexpr size_t MAX_RULES_PER_CAP = 16;

    using PromptHandler = std::function<void(
        const PermissionRequest& req,
        bool allowRemember,
        std::function<void(GrantResult)> onResult
    )>;

    static PermissionManager& getInstance();

    // Carga políticas y reglas desde el namespace NVS "cbdos_perm".
    void init();

    // Desacopla core/src/system/ de LVGL registrando el presentador de modal.
    void setPromptHandler(PromptHandler handler);

    // Políticas globales por capacidad
    GlobalPolicy getGlobalPolicy(Capability cap) const;
    void setGlobalPolicy(Capability cap, GlobalPolicy policy);

    // Reglas persistidas para apps nativas (CallerOrigin::SystemNative)
    AppRule getAppRule(Capability cap, const std::string& appId) const;
    void setAppRule(Capability cap, const std::string& appId, const std::string& appName, AppRule rule);
    void removeAppRule(Capability cap, const std::string& appId);
    std::vector<AppRuleEntry> getAppRules(Capability cap) const;

    // Decisión de acceso (Zero-Trust: LuaScript y External siempre preguntan)
    void requestAccess(const PermissionRequest& req, std::function<void(GrantResult)> onResult);

    // Uso activo y corte de emergencia (1-Tap Emergency Cut)
    uint32_t beginActiveUsage(Capability cap, const std::string& appName, std::function<void()> onRevoke);
    void endActiveUsage(uint32_t token);
    void revokeActive(Capability cap);
    void revokeAllActive();

    bool isCapabilityInUse(Capability cap) const;
    std::string getActiveAppName(Capability cap) const;
    std::vector<ActiveUsageInfo> getActiveUsages() const;

    // Drenado reactivo en el hilo LVGL (cero polling)
    bool consumePrivacyDirty();

private:
    static constexpr size_t CAP_COUNT = static_cast<size_t>(Capability::Count);

    struct ActiveUsageEntry {
        uint32_t token = 0;
        Capability capability = Capability::Camera;
        std::string appName;
        std::function<void()> onRevoke;
    };

    PermissionManager();
    ~PermissionManager() = default;
    PermissionManager(const PermissionManager&) = delete;
    PermissionManager& operator=(const PermissionManager&) = delete;

    static size_t capIndex(Capability cap);
    void saveGlobalPolicyLocked(Capability cap, GlobalPolicy policy);
    void saveRulesLocked(Capability cap);
    void loadRulesLocked(Capability cap, const std::string& json);

    mutable std::mutex m_mutex;
    GlobalPolicy m_globalPolicies[CAP_COUNT];
    std::vector<AppRuleEntry> m_rules[CAP_COUNT];
    std::vector<ActiveUsageEntry> m_activeUsages;
    PromptHandler m_promptHandler;
    uint32_t m_nextToken = 1;
    std::atomic<bool> m_privacyDirty{false};
};

} // namespace permissions
} // namespace cbdos
