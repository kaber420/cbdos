#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <functional>
#include <string>
#include <vector>

#include "kerberos_core/cred_store.h"
#include "kerberos_core/u2f.h"
#include "kerberos_core/ctap2.h"
#include "kerberos_core/ctaphid_dispatch.h"
#include "kerberos_crypto.h"
#include "kerberos_attestation.h"

namespace cbdos {
namespace security {

class KerberosManager {
public:
    using UsbSendCallback = std::function<void(const uint8_t packet[64])>;
    using PresenceRequestCallback = std::function<void(const std::string& appName, bool isRegistration)>;

    struct PresenceRequest {
        std::string rpId;
        std::string userName;
        bool isRegistration = false;
    };

    struct AccountInfo {
        uint8_t id[64];
        uint8_t idLen = 0;
        bool isResident = false;
        std::string rpId;
        std::string userName;
        uint32_t signCount = 0;
    };

    static KerberosManager& instance() {
        static KerberosManager s_instance;
        return s_instance;
    }

    void init();
    void reset();

    void setUsbSendCallback(UsbSendCallback cb);
    void setPresenceRequestCallback(PresenceRequestCallback cb);

    void handleIncomingUsbReport(const uint8_t pkt[64]);

    // Gestion de presencia de usuario (aprobacion/rechazo interactivo UI)
    void approvePresence();
    void denyPresence();
    bool isPresencePending() const { return m_pendingPresence; }
    bool isRegistration() const { return m_isRegistration; }
    std::string getPendingRpId() const { return m_pendingRpId; }
    std::string getPendingUserName() const { return m_pendingUserName; }
    PresenceRequest getPresenceRequest() const { return {m_pendingRpId, m_pendingUserName, m_isRegistration}; }

    // Gestion de cuentas registradas en NVS
    std::vector<AccountInfo> listAccounts() const;
    size_t getAccountCount() const;
    bool deleteAccount(const uint8_t* id, uint8_t idLen);
    void wipeAllAccounts();
    uint32_t getAccountsRevision() const { return m_accountsRevision; }

    // Gestion de PIN FIDO2 (ClientPIN)
    bool isPinSet(uint8_t* outRetries = nullptr) const;
    bool setOrChangePin(const std::string& newPin);
    void clearPin();

    uint32_t getSignatureCounter() const { return m_counter; }
    uint32_t getPacketsReceivedCount() const { return m_packetsReceived; }
    uint8_t getLastCommand() const { return m_lastCommand; }

private:
    KerberosManager();
    ~KerberosManager() = default;

    void persistCounter();

    static void sinkThunk(const uint8_t pkt[64], void* ctx);
    static uint16_t u2fThunk(const uint8_t* req, uint16_t rl, uint8_t* resp, uint16_t cap, void* ctx);
    static uint16_t ctap2Thunk(const uint8_t* req, uint16_t rl, uint8_t* resp, uint16_t cap, void* ctx);
    static void onRequestInfoThunk(const char* rpId, const char* userName, bool isReg, void* ctx);
    static bool userPresentThunk(void* ctx);

    bool m_initialized = false;
    uint8_t m_devKey[32];
    uint32_t m_counter = 0;

    ctaphid_ctx_t m_ctaphidCtx;
    u2f_cfg_t m_u2fCfg;
    ctap2_cfg_t m_ctap2Cfg;
    ctap2_pin_rt m_pinRt;

    UsbSendCallback m_sendCb = nullptr;
    PresenceRequestCallback m_presenceCb = nullptr;

    volatile bool m_pendingPresence = false;
    volatile bool m_presenceApproved = false;
    volatile bool m_presenceDenied = false;
    bool m_isRegistration = false;
    std::string m_pendingRpId;
    std::string m_pendingUserName;
    uint32_t m_currentCid = 0xFFFFFFFF;
    uint32_t m_packetsReceived = 0;
    uint8_t m_lastCommand = 0;
    volatile uint32_t m_accountsRevision = 1;
};

} // namespace security
} // namespace cbdos
