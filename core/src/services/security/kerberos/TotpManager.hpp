#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

namespace cbdos {
namespace security {

struct TotpEntry {
    uint32_t slotId = 0;
    std::string label;
    uint8_t secret[64] = {0};
    uint8_t secretLen = 0;
};

// Gestor RFC 6238 TOTP (6 digitos, 30s, HMAC-SHA1) con persistencia NVS.
class TotpManager {
public:
    static TotpManager& instance();

    std::vector<TotpEntry> listEntries() const;
    bool addEntry(const std::string& label, const std::string& base32OrUri, std::string* outError = nullptr);
    bool deleteEntry(uint32_t slotId);
    void wipeAll();

    uint32_t getRevision() const { return m_revision; }

    static bool decodeBase32(const std::string& input, uint8_t* outBuf, size_t maxOut, size_t* outLen);
    static bool computeTotp6(const uint8_t* secret, size_t secretLen, uint64_t unixTime, uint32_t* outCode);

private:
    TotpManager() = default;
    volatile uint32_t m_revision = 1;
};

} // namespace security
} // namespace cbdos
