#include "cred_store.h"
#include <string.h>
#include <stdio.h>

static const char *NS = "kerbcred";

// Legacy v1 layout for automatic migration of previously stored credentials
typedef struct {
    uint8_t  id[32];
    uint8_t  rpIdHash[32];
    uint8_t  userId[64];
    uint8_t  userIdLen;
    char     name[32];
    uint8_t  wrappedKey[60];
    uint32_t signCount;
} cred_record_v1;

static void migrate_v1(const cred_record_v1 *v1, cred_record *out) {
    memset(out, 0, sizeof(*out));
    memcpy(out->id, v1->id, 32);
    out->idLen = 32;
    out->isResident = 1;
    out->revoked = 0;
    out->userIdLen = v1->userIdLen;
    memcpy(out->rpIdHash, v1->rpIdHash, 32);
    memcpy(out->userId, v1->userId, sizeof(out->userId));
    strncpy(out->rpId, "Passkey previa", sizeof(out->rpId) - 1);
    strncpy(out->name, v1->name, sizeof(out->name) - 1);
    memcpy(out->wrappedKey, v1->wrappedKey, sizeof(out->wrappedKey));
    out->signCount = v1->signCount;
}

#ifdef ARDUINO
#include <Preferences.h>

static int raw_slot_count(void) {
    Preferences p;
    if (!p.begin(NS, true)) return 0;
    int n = (int)p.getUInt("n", 0);
    p.end();
    return n;
}

static bool raw_set_slot_count(int n) {
    Preferences p;
    if (!p.begin(NS, false)) return false;
    bool ok = (p.putUInt("n", (uint32_t)n) > 0);
    p.end();
    return ok;
}

static bool raw_load_slot(int i, cred_record *r) {
    char key[12]; snprintf(key, sizeof key, "r%d", i);
    Preferences p;
    if (!p.begin(NS, true)) return false;
    size_t blen = p.getBytesLength(key);
    bool ok = false;
    if (blen == sizeof(cred_record)) {
        ok = (p.getBytes(key, r, sizeof(cred_record)) == sizeof(cred_record));
    } else if (blen == sizeof(cred_record_v1)) {
        cred_record_v1 v1;
        if (p.getBytes(key, &v1, sizeof(v1)) == sizeof(v1)) {
            migrate_v1(&v1, r);
            ok = true;
        }
    }
    p.end();
    return ok;
}

static bool raw_save_slot(int i, const cred_record *r) {
    char key[12]; snprintf(key, sizeof key, "r%d", i);
    Preferences p;
    if (!p.begin(NS, false)) return false;
    size_t put = p.putBytes(key, r, sizeof(*r));
    p.end();
    return put == sizeof(*r);
}

static void raw_wipe_all(void) {
    Preferences p;
    if (!p.begin(NS, false)) return;
    p.clear();
    p.end();
}

#else
#include <nvs_flash.h>
#include <nvs.h>

static int raw_slot_count(void) {
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return 0;
    uint32_t n = 0;
    nvs_get_u32(h, "n", &n);
    nvs_close(h);
    return (int)n;
}

static bool raw_set_slot_count(int n) {
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t err = nvs_set_u32(h, "n", (uint32_t)n);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err == ESP_OK;
}

static bool raw_load_slot(int i, cred_record *r) {
    char key[12]; snprintf(key, sizeof key, "r%d", i);
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return false;
    size_t blen = 0;
    bool ok = false;
    if (nvs_get_blob(h, key, nullptr, &blen) == ESP_OK) {
        if (blen == sizeof(cred_record)) {
            ok = (nvs_get_blob(h, key, r, &blen) == ESP_OK && blen == sizeof(cred_record));
        } else if (blen == sizeof(cred_record_v1)) {
            cred_record_v1 v1;
            if (nvs_get_blob(h, key, &v1, &blen) == ESP_OK && blen == sizeof(v1)) {
                migrate_v1(&v1, r);
                ok = true;
            }
        }
    }
    nvs_close(h);
    return ok;
}

static bool raw_save_slot(int i, const cred_record *r) {
    char key[12]; snprintf(key, sizeof key, "r%d", i);
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t err = nvs_set_blob(h, key, r, sizeof(*r));
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err == ESP_OK;
}

static void raw_wipe_all(void) {
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_erase_all(h);
    nvs_commit(h);
    nvs_close(h);
}
#endif

static bool same_user(const cred_record *a, const cred_record *b) {
    return !a->revoked &&
           a->isResident == b->isResident &&
           memcmp(a->rpIdHash, b->rpIdHash, 32) == 0 &&
           b->userIdLen > 0 &&
           a->userIdLen == b->userIdLen &&
           memcmp(a->userId, b->userId, b->userIdLen) == 0;
}

static bool same_id(const cred_record *r, const uint8_t *id, uint8_t idLen) {
    return r->idLen == idLen && memcmp(r->id, id, idLen) == 0;
}

static int nvs_add(cred_store *, const cred_record *r) {
    int n = raw_slot_count();
    for (int i = 0; i < n; i++) {
        cred_record existing;
        if (raw_load_slot(i, &existing) && same_user(&existing, r)) {
            return raw_save_slot(i, r) ? 0 : -1;
        }
    }
    if (!raw_save_slot(n, r)) return -1;
    return raw_set_slot_count(n + 1) ? 0 : -1;
}

static int nvs_find(cred_store *, const uint8_t rp[32], cred_record *out, int index, int *total) {
    int n = raw_slot_count(), count = 0, ret = -1;
    for (int i = n - 1; i >= 0; i--) {
        cred_record r;
        if (!raw_load_slot(i, &r)) continue;
        if (!r.revoked && r.isResident == 1 && memcmp(r.rpIdHash, rp, 32) == 0) {
            if (count == index) {
                if (out) *out = r;
                ret = 0;
            }
            count++;
        }
    }
    if (total) *total = count;
    return ret;
}

static int nvs_find_any_by_id(cred_store *, const uint8_t *id, uint8_t idLen, cred_record *out) {
    int n = raw_slot_count();
    for (int i = n - 1; i >= 0; i--) {
        cred_record r;
        if (!raw_load_slot(i, &r)) continue;
        if (same_id(&r, id, idLen)) {
            if (out) *out = r;
            return 0;
        }
    }
    return -1;
}

static int nvs_update(cred_store *, const uint8_t *id, uint8_t idLen, uint32_t nc) {
    int n = raw_slot_count();
    for (int i = n - 1; i >= 0; i--) {
        cred_record r;
        if (!raw_load_slot(i, &r)) continue;
        if (!r.revoked && same_id(&r, id, idLen)) {
            r.signCount = nc;
            return raw_save_slot(i, &r) ? 0 : -1;
        }
    }
    return -1;
}

static int nvs_count(cred_store *) {
    int n = raw_slot_count(), active = 0;
    for (int i = 0; i < n; i++) {
        cred_record r;
        if (raw_load_slot(i, &r) && !r.revoked) active++;
    }
    return active;
}

static int nvs_get_at(cred_store *, int active_index, cred_record *out) {
    int n = raw_slot_count(), active = 0;
    for (int i = n - 1; i >= 0; i--) {
        cred_record r;
        if (!raw_load_slot(i, &r) || r.revoked) continue;
        if (active == active_index) {
            if (out) *out = r;
            return 0;
        }
        active++;
    }
    return -1;
}

static int nvs_remove_by_id(cred_store *, const uint8_t *id, uint8_t idLen) {
    int n = raw_slot_count();
    for (int i = n - 1; i >= 0; i--) {
        cred_record r;
        if (!raw_load_slot(i, &r)) continue;
        if (same_id(&r, id, idLen)) {
            r.revoked = 1;
            memset(r.wrappedKey, 0, sizeof(r.wrappedKey));
            memset(r.userId, 0, sizeof(r.userId));
            return raw_save_slot(i, &r) ? 0 : -1;
        }
    }
    return -1;
}

static void nvs_wipe(cred_store *) {
    raw_wipe_all();
}

static cred_store S = {
    nvs_add,
    nvs_find,
    nvs_find_any_by_id,
    nvs_update,
    nvs_count,
    nvs_get_at,
    nvs_remove_by_id,
    nvs_wipe
};

cred_store *cred_store_nvs(void) { return &S; }
