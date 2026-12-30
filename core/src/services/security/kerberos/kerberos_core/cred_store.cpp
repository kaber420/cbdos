#include "cred_store.h"
#include <string.h>

#define MEM_MAX 32
struct mem_store {
    cred_store  base;
    cred_record recs[MEM_MAX];
    int         n;
};
static mem_store g_mem;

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

static int mem_add(cred_store *s, const cred_record *r) {
    mem_store *m = (mem_store *)s;
    for (int i = 0; i < m->n; i++) {
        if (same_user(&m->recs[i], r)) {
            m->recs[i] = *r;
            return 0;
        }
    }
    if (m->n >= MEM_MAX) return -1;
    m->recs[m->n++] = *r;
    return 0;
}

static int mem_find(cred_store *s, const uint8_t rp[32], cred_record *out, int index, int *total) {
    mem_store *m = (mem_store *)s;
    int count = 0, ret = -1;
    for (int i = m->n - 1; i >= 0; i--) {
        if (!m->recs[i].revoked && m->recs[i].isResident == 1 &&
            memcmp(m->recs[i].rpIdHash, rp, 32) == 0) {
            if (count == index) { *out = m->recs[i]; ret = 0; }
            count++;
        }
    }
    if (total) *total = count;
    return ret;
}

static int mem_find_any_by_id(cred_store *s, const uint8_t *id, uint8_t idLen, cred_record *out) {
    mem_store *m = (mem_store *)s;
    for (int i = m->n - 1; i >= 0; i--) {
        if (same_id(&m->recs[i], id, idLen)) {
            if (out) *out = m->recs[i];
            return 0;
        }
    }
    return -1;
}

static int mem_update(cred_store *s, const uint8_t *id, uint8_t idLen, uint32_t nc) {
    mem_store *m = (mem_store *)s;
    for (int i = m->n - 1; i >= 0; i--) {
        if (!m->recs[i].revoked && same_id(&m->recs[i], id, idLen)) {
            m->recs[i].signCount = nc;
            return 0;
        }
    }
    return -1;
}

static int mem_count(cred_store *s) {
    mem_store *m = (mem_store *)s;
    int c = 0;
    for (int i = 0; i < m->n; i++) {
        if (!m->recs[i].revoked) c++;
    }
    return c;
}

static int mem_get_at(cred_store *s, int active_index, cred_record *out) {
    mem_store *m = (mem_store *)s;
    int c = 0;
    for (int i = m->n - 1; i >= 0; i--) {
        if (!m->recs[i].revoked) {
            if (c == active_index) {
                if (out) *out = m->recs[i];
                return 0;
            }
            c++;
        }
    }
    return -1;
}

static int mem_remove_by_id(cred_store *s, const uint8_t *id, uint8_t idLen) {
    mem_store *m = (mem_store *)s;
    for (int i = m->n - 1; i >= 0; i--) {
        if (same_id(&m->recs[i], id, idLen)) {
            m->recs[i].revoked = 1;
            memset(m->recs[i].wrappedKey, 0, sizeof(m->recs[i].wrappedKey));
            memset(m->recs[i].userId, 0, sizeof(m->recs[i].userId));
            return 0;
        }
    }
    return -1;
}

static void mem_wipe(cred_store *s) { ((mem_store *)s)->n = 0; }

cred_store *cred_store_mem(void) {
    g_mem.base.add            = mem_add;
    g_mem.base.find_by_rp     = mem_find;
    g_mem.base.find_any_by_id = mem_find_any_by_id;
    g_mem.base.update_counter = mem_update;
    g_mem.base.count          = mem_count;
    g_mem.base.get_at         = mem_get_at;
    g_mem.base.remove_by_id   = mem_remove_by_id;
    g_mem.base.wipe           = mem_wipe;
    g_mem.n = 0;
    return &g_mem.base;
}
