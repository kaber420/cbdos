#include "TotpManager.hpp"
#include "mbedtls/md.h"
#include <cstdio>
#include <cstring>
#include <cctype>

#ifdef ARDUINO
#include <Preferences.h>
#else
#include <nvs_flash.h>
#include <nvs.h>
#endif

namespace cbdos {
namespace security {

namespace {

constexpr const char* kNs = "kerbtotp";
constexpr int kMaxSlots = 32;

struct TotpRecord {
    uint8_t active;
    uint8_t secretLen;
    char label[56];
    uint8_t secret[64];
};

#ifdef ARDUINO

int raw_slot_count() {
    Preferences p;
    if (!p.begin(kNs, true)) return 0;
    int n = (int)p.getUInt("n", 0);
    p.end();
    return n;
}

bool raw_set_slot_count(int n) {
    Preferences p;
    if (!p.begin(kNs, false)) return false;
    bool ok = (p.putUInt("n", (uint32_t)n) > 0);
    p.end();
    return ok;
}

bool raw_load_slot(int i, TotpRecord* r) {
    char key[12];
    snprintf(key, sizeof(key), "t%d", i);
    Preferences p;
    if (!p.begin(kNs, true)) return false;
    size_t got = p.getBytes(key, r, sizeof(*r));
    p.end();
    return got == sizeof(*r);
}

bool raw_save_slot(int i, const TotpRecord* r) {
    char key[12];
    snprintf(key, sizeof(key), "t%d", i);
    Preferences p;
    if (!p.begin(kNs, false)) return false;
    size_t put = p.putBytes(key, r, sizeof(*r));
    p.end();
    return put == sizeof(*r);
}

void raw_wipe_all() {
    Preferences p;
    if (!p.begin(kNs, false)) return;
    p.clear();
    p.end();
}

#else

int raw_slot_count() {
    nvs_handle_t h;
    if (nvs_open(kNs, NVS_READONLY, &h) != ESP_OK) return 0;
    uint32_t n = 0;
    nvs_get_u32(h, "n", &n);
    nvs_close(h);
    return (int)n;
}

bool raw_set_slot_count(int n) {
    nvs_handle_t h;
    if (nvs_open(kNs, NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t err = nvs_set_u32(h, "n", (uint32_t)n);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err == ESP_OK;
}

bool raw_load_slot(int i, TotpRecord* r) {
    char key[12];
    snprintf(key, sizeof(key), "t%d", i);
    nvs_handle_t h;
    if (nvs_open(kNs, NVS_READONLY, &h) != ESP_OK) return false;
    size_t len = sizeof(*r);
    esp_err_t err = nvs_get_blob(h, key, r, &len);
    nvs_close(h);
    return err == ESP_OK && len == sizeof(*r);
}

bool raw_save_slot(int i, const TotpRecord* r) {
    char key[12];
    snprintf(key, sizeof(key), "t%d", i);
    nvs_handle_t h;
    if (nvs_open(kNs, NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t err = nvs_set_blob(h, key, r, sizeof(*r));
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err == ESP_OK;
}

void raw_wipe_all() {
    nvs_handle_t h;
    if (nvs_open(kNs, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_erase_all(h);
    nvs_commit(h);
    nvs_close(h);
}
#endif

int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

std::string urlDecode(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '%' && i + 2 < s.size()) {
            int hi = hexVal(s[i + 1]);
            int lo = hexVal(s[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back((char)((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        if (s[i] == '+') out.push_back(' ');
        else out.push_back(s[i]);
    }
    return out;
}

bool parseOtpAuthUri(const std::string& uri, std::string& outLabel, std::string& outSecret) {
    const std::string prefix = "otpauth://totp/";
    if (uri.size() <= prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); i++) {
        if (std::tolower((unsigned char)uri[i]) != prefix[i]) return false;
    }

    size_t qPos = uri.find('?', prefix.size());
    std::string rawLabel = (qPos == std::string::npos)
        ? uri.substr(prefix.size())
        : uri.substr(prefix.size(), qPos - prefix.size());
    outLabel = urlDecode(rawLabel);

    if (qPos == std::string::npos) return false;
    std::string query = uri.substr(qPos + 1);
    size_t pos = 0;
    while (pos < query.size()) {
        size_t amp = query.find('&', pos);
        std::string pair = (amp == std::string::npos) ? query.substr(pos) : query.substr(pos, amp - pos);
        if (pair.rfind("secret=", 0) == 0 || pair.rfind("SECRET=", 0) == 0) {
            outSecret = pair.substr(7);
            return !outSecret.empty();
        }
        if (amp == std::string::npos) break;
        pos = amp + 1;
    }
    return false;
}

} // namespace

TotpManager& TotpManager::instance() {
    static TotpManager s_instance;
    return s_instance;
}

bool TotpManager::decodeBase32(const std::string& input, uint8_t* outBuf, size_t maxOut, size_t* outLen) {
    if (!outBuf || !outLen) return false;
    uint32_t buffer = 0;
    int bitsLeft = 0;
    size_t count = 0;

    for (char ch : input) {
        if (ch == ' ' || ch == '-' || ch == '=' || ch == '\r' || ch == '\n' || ch == '\t') {
            continue;
        }
        int val = -1;
        char u = (char)std::toupper((unsigned char)ch);
        if (u >= 'A' && u <= 'Z') {
            val = u - 'A';
        } else if (u >= '2' && u <= '7') {
            val = 26 + (u - '2');
        } else {
            return false;
        }

        buffer = (buffer << 5) | (uint32_t)val;
        bitsLeft += 5;
        if (bitsLeft >= 8) {
            if (count >= maxOut) return false;
            outBuf[count++] = (uint8_t)((buffer >> (bitsLeft - 8)) & 0xFF);
            bitsLeft -= 8;
        }
    }

    if (count == 0) return false;
    *outLen = count;
    return true;
}

bool TotpManager::computeTotp6(const uint8_t* secret, size_t secretLen, uint64_t unixTime, uint32_t* outCode) {
    if (!secret || secretLen == 0 || !outCode) return false;

    uint64_t counter = unixTime / 30ULL;
    uint8_t msg[8];
    for (int i = 7; i >= 0; i--) {
        msg[i] = (uint8_t)(counter & 0xFF);
        counter >>= 8;
    }

    const mbedtls_md_info_t* mdInfo = mbedtls_md_info_from_type(MBEDTLS_MD_SHA1);
    if (!mdInfo) return false;

    uint8_t digest[20] = {0};
    if (mbedtls_md_hmac(mdInfo, secret, secretLen, msg, sizeof(msg), digest) != 0) {
        return false;
    }

    int offset = digest[19] & 0x0F;
    uint32_t binCode = ((uint32_t)(digest[offset] & 0x7F) << 24) |
                       ((uint32_t)(digest[offset + 1] & 0xFF) << 16) |
                       ((uint32_t)(digest[offset + 2] & 0xFF) << 8) |
                       ((uint32_t)(digest[offset + 3] & 0xFF));

    *outCode = binCode % 1000000U;
    return true;
}

std::vector<TotpEntry> TotpManager::listEntries() const {
    std::vector<TotpEntry> out;
    int n = raw_slot_count();
    if (n > kMaxSlots) n = kMaxSlots;
    for (int i = 0; i < n; i++) {
        TotpRecord r;
        if (raw_load_slot(i, &r) && r.active && r.secretLen > 0 && r.secretLen <= sizeof(r.secret)) {
            TotpEntry e;
            e.slotId = (uint32_t)i;
            e.label = r.label;
            e.secretLen = r.secretLen;
            memcpy(e.secret, r.secret, r.secretLen);
            out.push_back(e);
        }
    }
    return out;
}

bool TotpManager::addEntry(const std::string& label, const std::string& base32OrUri, std::string* outError) {
    std::string finalLabel = label;
    std::string rawSecret = base32OrUri;

    if (base32OrUri.rfind("otpauth://", 0) == 0 || base32OrUri.rfind("OTPAUTH://", 0) == 0) {
        std::string uriLabel;
        std::string uriSecret;
        if (!parseOtpAuthUri(base32OrUri, uriLabel, uriSecret)) {
            if (outError) *outError = "URI otpauth invalida";
            return false;
        }
        rawSecret = uriSecret;
        if (finalLabel.empty()) finalLabel = uriLabel;
    }

    if (finalLabel.empty()) finalLabel = "Cuenta 2FA";

    uint8_t decoded[64] = {0};
    size_t decodedLen = 0;
    if (!decodeBase32(rawSecret, decoded, sizeof(decoded), &decodedLen)) {
        if (outError) *outError = "Secreto Base32 invalido";
        return false;
    }

    TotpRecord rec;
    memset(&rec, 0, sizeof(rec));
    rec.active = 1;
    rec.secretLen = (uint8_t)decodedLen;
    strncpy(rec.label, finalLabel.c_str(), sizeof(rec.label) - 1);
    memcpy(rec.secret, decoded, decodedLen);

    int n = raw_slot_count();
    if (n > kMaxSlots) n = kMaxSlots;
    for (int i = 0; i < n; i++) {
        TotpRecord existing;
        if (raw_load_slot(i, &existing) && !existing.active) {
            if (!raw_save_slot(i, &rec)) {
                if (outError) *outError = "Error guardando en NVS";
                return false;
            }
            m_revision = m_revision + 1;
            return true;
        }
    }

    if (n >= kMaxSlots) {
        if (outError) *outError = "Memoria 2FA llena (max 32)";
        return false;
    }

    if (!raw_save_slot(n, &rec) || !raw_set_slot_count(n + 1)) {
        if (outError) *outError = "Error guardando en NVS";
        return false;
    }
    m_revision = m_revision + 1;
    return true;
}

bool TotpManager::deleteEntry(uint32_t slotId) {
    int n = raw_slot_count();
    if ((int)slotId >= n) return false;
    TotpRecord rec;
    memset(&rec, 0, sizeof(rec));
    if (!raw_save_slot((int)slotId, &rec)) return false;
    m_revision = m_revision + 1;
    return true;
}

void TotpManager::wipeAll() {
    raw_wipe_all();
    m_revision = m_revision + 1;
}

} // namespace security
} // namespace cbdos
