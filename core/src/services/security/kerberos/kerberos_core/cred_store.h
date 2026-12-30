#pragma once
#include <stdint.h>
#include <stddef.h>

// Stored FIDO2 / WebAuthn credential metadata.
// Private keys are wrapped under the device key (60B keywrap handle).
typedef struct {
    uint8_t  id[64];          // credential id (32B resident, 60B non-resident)
    uint8_t  idLen;           // actual id length (32 or 60)
    uint8_t  isResident;      // 1 = discoverable Passkey (rk=true), 0 = WebAuthn linked (rk=false)
    uint8_t  revoked;         // 1 = deleted/revoked on device
    uint8_t  userIdLen;
    uint8_t  rpIdHash[32];
    uint8_t  userId[64];
    char     rpId[64];        // domain name, e.g. "webauthn.io"
    char     name[48];        // account username / displayName, e.g. "kaber420"
    uint8_t  wrappedKey[60];  // KW_HANDLE_LEN
    uint32_t signCount;
} cred_record;

// Storage interface. The in-memory impl is for host tests; the NVS impl backs
// the device.
typedef struct cred_store {
    int  (*add)(struct cred_store *, const cred_record *);
    // Return the match at `index` (newest-first) among active resident credentials
    // for rpIdHash into `out`, set *total to how many match. Returns 0 if valid.
    int  (*find_by_rp)(struct cred_store *, const uint8_t rpIdHash[32],
                       cred_record *out, int index, int *total);
    // Find any record (active or revoked, resident or non-resident) by credential id.
    int  (*find_any_by_id)(struct cred_store *, const uint8_t *id, uint8_t idLen,
                           cred_record *out);
    int  (*update_counter)(struct cred_store *, const uint8_t *id, uint8_t idLen,
                           uint32_t newCount);
    // Count active (non-revoked) records.
    int  (*count)(struct cred_store *);
    // Get the active_index-th active record (newest-first). Returns 0 if valid.
    int  (*get_at)(struct cred_store *, int active_index, cred_record *out);
    // Revoke/delete a record by id and zero its secret material.
    int  (*remove_by_id)(struct cred_store *, const uint8_t *id, uint8_t idLen);
    // Remove all stored credentials (authenticatorReset / wipe). May be null.
    void (*wipe)(struct cred_store *);
} cred_store;

cred_store *cred_store_mem(void);   // in-memory, reset on each call (tests)
cred_store *cred_store_nvs(void);   // NVS-backed (device only)
