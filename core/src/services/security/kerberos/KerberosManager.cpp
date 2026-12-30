#include "KerberosManager.hpp"
#include <string.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <Preferences.h>
#else
#include <nvs_flash.h>
#include <nvs.h>
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static inline uint32_t millis() {
    return (uint32_t)(esp_timer_get_time() / 1000);
}
static inline void delay(uint32_t ms) {
    vTaskDelay(pdMS_TO_TICKS(ms));
}
#endif

#include <lvgl.h>
#include "cbdos/ui.hpp"
#include "cbdos/input.hpp"

extern cred_store* cred_store_nvs(void);
extern pin_store* pin_store_nvs(void);

namespace cbdos {
namespace security {

static const uint8_t KERB_AAGUID[16] = {
    0x4B, 0x45, 0x52, 0x42, 0x45, 0x52, 0x4F, 0x53,
    0x50, 0x4F, 0x53, 0x45, 0x49, 0x44, 0x4F, 0x4E
};

KerberosManager::KerberosManager() {
    memset(m_devKey, 0, sizeof(m_devKey));
    memset(&m_ctaphidCtx, 0, sizeof(m_ctaphidCtx));
    memset(&m_u2fCfg, 0, sizeof(m_u2fCfg));
    memset(&m_ctap2Cfg, 0, sizeof(m_ctap2Cfg));
    memset(&m_pinRt, 0, sizeof(m_pinRt));
}

void KerberosManager::init() {
    if (m_initialized) return;

    const kerb_crypto_t* cy = kerb_mbedtls_crypto();

#ifdef ARDUINO
    Preferences prefs;
    prefs.begin("kerberos", false);
    if (prefs.getBytesLength("devkey") == 32) {
        prefs.getBytes("devkey", m_devKey, 32);
    } else {
        if (cy && cy->rand) {
            cy->rand(m_devKey, sizeof(m_devKey), nullptr);
        }
        prefs.putBytes("devkey", m_devKey, 32);
    }
    m_counter = prefs.getUInt("ctr", 0);
    prefs.end();
#else
    nvs_handle_t nh;
    if (nvs_open("kerberos", NVS_READWRITE, &nh) == ESP_OK) {
        size_t len = 32;
        if (nvs_get_blob(nh, "devkey", m_devKey, &len) != ESP_OK || len != 32) {
            if (cy && cy->rand) {
                cy->rand(m_devKey, sizeof(m_devKey), nullptr);
            }
            nvs_set_blob(nh, "devkey", m_devKey, 32);
            nvs_commit(nh);
        }
        uint32_t ctr = 0;
        if (nvs_get_u32(nh, "ctr", &ctr) == ESP_OK) {
            m_counter = ctr;
        }
        nvs_close(nh);
    } else if (cy && cy->rand) {
        cy->rand(m_devKey, sizeof(m_devKey), nullptr);
    }
#endif

    // Configuración U2F / CTAP1
    m_u2fCfg.cy = cy;
    m_u2fCfg.devkey = m_devKey;
    m_u2fCfg.att_cert = KERB_ATT_CERT;
    m_u2fCfg.att_cert_len = KERB_ATT_CERT_LEN;
    m_u2fCfg.att_priv = KERB_ATT_PRIV;
    m_u2fCfg.counter = &m_counter;
    m_u2fCfg.user_present = userPresentThunk;
    m_u2fCfg.ui = this;

    // Configuración CTAP2 / WebAuthn
    m_ctap2Cfg.cy = cy;
    m_ctap2Cfg.devkey = m_devKey;
    m_ctap2Cfg.aaguid = KERB_AAGUID;
    m_ctap2Cfg.att_cert = KERB_ATT_CERT;
    m_ctap2Cfg.att_cert_len = KERB_ATT_CERT_LEN;
    m_ctap2Cfg.att_priv = KERB_ATT_PRIV;
    m_ctap2Cfg.user_present = userPresentThunk;
    m_ctap2Cfg.ui = this;
    m_ctap2Cfg.on_request_info = onRequestInfoThunk;
    m_ctap2Cfg.counter = &m_counter;
    m_ctap2Cfg.store = cred_store_nvs(); // Resident credentials en NVS
    
    memset(&m_pinRt, 0, sizeof(m_pinRt));
    m_pinRt.boot_ms = millis();
    m_ctap2Cfg.pin = pin_store_nvs();     // ClientPIN store en NVS
    m_ctap2Cfg.pin_rt = &m_pinRt;

    // Inicializar despachador CTAPHID
    ctaphid_ctx_init(&m_ctaphidCtx, sinkThunk, this, u2fThunk, &m_u2fCfg);
    ctaphid_set_cbor(&m_ctaphidCtx, ctap2Thunk, &m_ctap2Cfg);

    m_initialized = true;
}

void KerberosManager::reset() {
    m_initialized = false;
    m_counter = 0;
    m_pendingPresence = false;
    m_presenceApproved = false;
    m_presenceDenied = false;
    m_pendingRpId.clear();
    init();
}

void KerberosManager::setUsbSendCallback(UsbSendCallback cb) {
    m_sendCb = cb;
}

void KerberosManager::setPresenceRequestCallback(PresenceRequestCallback cb) {
    m_presenceCb = cb;
}

void KerberosManager::persistCounter() {
#ifdef ARDUINO
    Preferences prefs;
    if (prefs.begin("kerberos", false)) {
        prefs.putUInt("ctr", m_counter);
        prefs.end();
    }
#else
    nvs_handle_t nh;
    if (nvs_open("kerberos", NVS_READWRITE, &nh) == ESP_OK) {
        nvs_set_u32(nh, "ctr", m_counter);
        nvs_commit(nh);
        nvs_close(nh);
    }
#endif
}

void KerberosManager::handleIncomingUsbReport(const uint8_t pkt[64]) {
    if (!m_initialized) init();
    m_packetsReceived++;
    if (pkt && (pkt[4] & 0x80)) {
        m_lastCommand = pkt[4] & ~0x80;
    }
    uint32_t prevCtr = m_counter;
    m_currentCid = ctaphid_dispatch(&m_ctaphidCtx, pkt);
    if (m_counter != prevCtr) {
        persistCounter();
        m_accountsRevision = m_accountsRevision + 1;
    } else if (m_lastCommand == 0x10 || m_lastCommand == 0x03) {
        // CTAPHID_CBOR / CTAPHID_MSG pueden haber creado o borrado credenciales
        m_accountsRevision = m_accountsRevision + 1;
    }
}

std::vector<KerberosManager::AccountInfo> KerberosManager::listAccounts() const {
    std::vector<AccountInfo> result;
    cred_store* store = cred_store_nvs();
    if (!store || !store->count || !store->get_at) return result;
    int total = store->count(store);
    if (total <= 0) return result;
    result.reserve((size_t)total);
    for (int i = 0; i < total; i++) {
        cred_record r;
        if (store->get_at(store, i, &r) != 0) break;
        AccountInfo info;
        memcpy(info.id, r.id, r.idLen);
        info.idLen = r.idLen;
        info.isResident = (r.isResident != 0);
        info.rpId = r.rpId;
        info.userName = r.name;
        info.signCount = r.signCount;
        result.push_back(info);
    }
    return result;
}

size_t KerberosManager::getAccountCount() const {
    cred_store* store = cred_store_nvs();
    if (!store || !store->count) return 0;
    int c = store->count(store);
    return c > 0 ? (size_t)c : 0;
}

bool KerberosManager::deleteAccount(const uint8_t* id, uint8_t idLen) {
    if (!id || idLen == 0) return false;
    cred_store* store = cred_store_nvs();
    if (!store || !store->remove_by_id) return false;
    if (store->remove_by_id(store, id, idLen) == 0) {
        m_accountsRevision = m_accountsRevision + 1;
        return true;
    }
    return false;
}

void KerberosManager::wipeAllAccounts() {
    cred_store* store = cred_store_nvs();
    if (store && store->wipe) {
        store->wipe(store);
        m_accountsRevision = m_accountsRevision + 1;
    }
}

bool KerberosManager::isPinSet(uint8_t* outRetries) const {
    pin_store* ps = pin_store_nvs();
    uint8_t h[16] = {0};
    uint8_t r = 8;
    bool set = (ps && ps->load && ps->load(ps, h, &r) == 1);
    if (outRetries) *outRetries = set ? r : 8;
    return set;
}

bool KerberosManager::setOrChangePin(const std::string& newPin) {
    if (newPin.size() < 4 || newPin.size() > 63) return false;
    pin_store* ps = pin_store_nvs();
    if (!ps || !ps->save) return false;
    const kerb_crypto_t* cy = kerb_mbedtls_crypto();
    if (!cy || !cy->sha256) return false;
    uint8_t fullHash[32] = {0};
    if (cy->sha256((const uint8_t*)newPin.data(), newPin.size(), fullHash, cy->ctx) != 0) {
        return false;
    }
    if (ps->save(ps, fullHash, 8) != 0) return false;
    m_pinRt.boot_fails = 0;
    m_pinRt.token_set = false;
    m_accountsRevision = m_accountsRevision + 1;
    return true;
}

void KerberosManager::clearPin() {
    pin_store* ps = pin_store_nvs();
    if (ps && ps->wipe) {
        ps->wipe(ps);
    }
    m_pinRt.boot_fails = 0;
    m_pinRt.token_set = false;
    m_accountsRevision = m_accountsRevision + 1;
}

void KerberosManager::approvePresence() {
    if (m_pendingPresence) {
        m_presenceApproved = true;
    }
}

void KerberosManager::denyPresence() {
    if (m_pendingPresence) {
        m_presenceDenied = true;
    }
}

void KerberosManager::sinkThunk(const uint8_t pkt[64], void* ctx) {
    auto* self = static_cast<KerberosManager*>(ctx);
    if (self && self->m_sendCb) {
        self->m_sendCb(pkt);
    }
}

uint16_t KerberosManager::u2fThunk(const uint8_t* req, uint16_t rl, uint8_t* resp, uint16_t cap, void* ctx) {
    auto* cfg = static_cast<const u2f_cfg_t*>(ctx);
    if (cfg && cfg->ui) {
        auto* self = static_cast<KerberosManager*>(cfg->ui);
        self->m_isRegistration = (req && rl > 1 && req[1] == 0x01); // U2F_REGISTER
        self->m_pendingRpId = "Llave U2F";
        self->m_pendingUserName.clear();
    }
    return u2f_handle(cfg, req, rl, resp, cap);
}

uint16_t KerberosManager::ctap2Thunk(const uint8_t* req, uint16_t rl, uint8_t* resp, uint16_t cap, void* ctx) {
    auto* cfg = static_cast<ctap2_cfg_t*>(ctx);
    if (cfg) {
        cfg->now_ms = millis();
    }
    return ctap2_handle(cfg, req, rl, resp, cap);
}

void KerberosManager::onRequestInfoThunk(const char* rpId, const char* userName, bool isReg, void* ctx) {
    auto* self = static_cast<KerberosManager*>(ctx);
    if (!self) return;
    self->m_pendingRpId = rpId ? rpId : "";
    self->m_pendingUserName = userName ? userName : "";
    self->m_isRegistration = isReg;
}

bool KerberosManager::userPresentThunk(void* ctx) {
    auto* self = static_cast<KerberosManager*>(ctx);
    if (!self) return false;

    self->m_pendingPresence = true;
    self->m_presenceApproved = false;
    self->m_presenceDenied = false;

    if (self->m_presenceCb) {
        self->m_presenceCb(self->m_pendingRpId, self->m_isRegistration);
    }

    // Esperar respuesta de usuario enviando keepalives (status 2 = user presence needed)
    uint32_t startMs = millis();
    uint32_t lastKeepalive = 0;
    while (self->m_pendingPresence) {
#ifdef ARDUINO
        // 1. Detección directa por hardware táctil (solo single-thread Arduino/S3)
        cbdos::input::TouchPoint tp;
        if (cbdos::input::getTouch(tp) && tp.isPressed) {
            self->m_pendingPresence = false;
            return true;
        }
#endif

        // 2. Detección por botón en UI (thread-safe vía flags volatile)
        if (self->m_presenceApproved) {
            self->m_pendingPresence = false;
            return true;
        }
        if (self->m_presenceDenied) {
            self->m_pendingPresence = false;
            return false;
        }

        // Timeout a los 30 segundos
        if (millis() - startMs > 30000) {
            self->m_pendingPresence = false;
            return false;
        }

        if (millis() - lastKeepalive >= 90) {
            if (self->m_currentCid != 0xFFFFFFFF) {
                ctaphid_keepalive(&self->m_ctaphidCtx, self->m_currentCid, 2);
            }
            lastKeepalive = millis();
        }

#ifdef ARDUINO
        // Bombeo del motor gráfico y táctil (en ESP-IDF lo gestiona LVGL_Port con mutex)
        lv_timer_handler();
        cbdos::ui::update();
#endif
        delay(10);
    }

    return false;
}

} // namespace security
} // namespace cbdos
