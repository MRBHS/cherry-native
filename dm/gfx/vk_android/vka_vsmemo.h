// EVOLVED: 281 / 282 item 7 / 284 item 1.3 — the recording thread's memo of shader-image (storage) views (vka_tex.c storage_view_rec): (texture ID, shape, storage flags)
// -> (image, view). An entry holds the ID's registration version, its texture's serial and the VkImage behind it; the caller checks, under the registry lock, that the
// serial still maps to that same image object with that same VkImage before the entry's image is touched.
// 284: 4,096 entries in sets of 4 ways (LRU) found by a mixed hash of the key; 283's table was direct-mapped (1,024 slots, index id*13 + dim*3 + flags), so keys that
// shared a slot pushed each other out, and its miss histogram's "none" mixed three cases. Now a miss is "empty" (the key was never kept), "evicted" (kept once, pushed out
// since) or "dropped" (its last resolve could not be kept). Free of Vulkan: dm/host/tests/t_android_vsmemo.c checks it
// EVOLVED: 285 item 7 — "evicted" was read from a bitmap of 65,536 key-hash bits set when a key was first kept and never cleared: once a run had kept tens of thousands
// of distinct keys (texture IDs the game registers anew) nearly every bit was set, and a key never kept before read as "evicted" (284: ~9,000 a window with the table
// far from full). A miss is now "evicted" only when the exact key is in the record of keys pushed out of their set (vsm_tab.ev, 8,192 entries by key hash); the counts
// of real evictions, sets used and entries in use come with it (vsm_stats)
#pragma once
#include <stdint.h>
#include <string.h>

#define VSM_WAYS 4
#define VSM_SETS 1024
#define VSM_N (VSM_WAYS * VSM_SETS)
typedef struct { int id, st; uint8_t dim, dropped; uint32_t ver; uint64_t serial, img, used; void *im; uint64_t v; } vsm_ent;
typedef struct { int id, st; uint8_t dim; } vsm_key;
#define VSM_EV 8192
typedef struct { vsm_ent e[VSM_N]; uint64_t tick; vsm_key ev[VSM_EV]; uint64_t evictions, puts; } vsm_tab;   // ev: keys pushed out of their set (285 item 7), by key hash
enum { VSM_MISS_EMPTY, VSM_MISS_EVICTED, VSM_MISS_DROPPED };

static inline uint32_t vsm_hash(int id, uint8_t dim, int st) {
    uint64_t x = (uint64_t)(uint32_t)id * 0x9E3779B97F4A7C15ull ^ ((uint64_t)dim << 40) ^ ((uint64_t)(uint32_t)st << 48);
    x ^= x >> 29; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 32; return (uint32_t)x;
}
static inline vsm_ent *vsm_set(vsm_tab *t, int id, uint8_t dim, int st) { return &t->e[(vsm_hash(id, dim, st) % VSM_SETS) * VSM_WAYS]; }
// The entry of this key in its set (kept or dropped), or NULL
static inline vsm_ent *vsm_find(vsm_tab *t, int id, uint8_t dim, int st) {
    vsm_ent *s = vsm_set(t, id, dim, st);
    for (int w = 0; w < VSM_WAYS; w++) if (s[w].id == id && id > 0 && s[w].st == st && s[w].dim == dim) return &s[w];
    return NULL;
}
static inline int vsm_hit(const vsm_ent *m, uint32_t ver, uint64_t serial, const void *im_now, uint64_t img_now) {
    return m && !m->dropped && m->v && m->ver == ver && m->serial == serial && serial && m->im && m->im == im_now && m->img == img_now;
}
static inline int vsm_miss_kind(vsm_tab *t, const vsm_ent *m, int id, uint8_t dim, int st) {
    if (m) return m->dropped || !m->v ? VSM_MISS_DROPPED : -1;   // (-1: the entry is there and a field differs: the caller names which)
    const vsm_key *k = &t->ev[vsm_hash(id, dim, st) % VSM_EV]; return k->id == id && id > 0 && k->st == st && k->dim == dim ? VSM_MISS_EVICTED : VSM_MISS_EMPTY;
}
static inline void vsm_evict_note(vsm_tab *t, const vsm_ent *m) { if (m->id > 0) { t->ev[vsm_hash(m->id, m->dim, m->st) % VSM_EV] = (vsm_key){m->id, m->st, m->dim}; t->evictions++; } }
static inline void vsm_forget_ev(vsm_tab *t, int id, uint8_t dim, int st) { vsm_key *k = &t->ev[vsm_hash(id, dim, st) % VSM_EV]; if (k->id == id && k->st == st && k->dim == dim) k->id = 0; }
// entries in use and sets with at least one (a scan of 4,096: once a pace window)
static inline void vsm_stats(const vsm_tab *t, int *used, int *sets) { *used = *sets = 0; for (int s = 0; s < VSM_SETS; s++) { int u = 0; for (int w = 0; w < VSM_WAYS; w++) u += t->e[s * VSM_WAYS + w].id > 0; *used += u; *sets += u > 0; } }
static inline void vsm_touch(vsm_tab *t, vsm_ent *m) { m->used = ++t->tick; }
// Keep (id, dim, st) -> view: in its own entry, else the set's first empty way, else its least recently used
static inline void vsm_put(vsm_tab *t, int id, uint8_t dim, int st, uint32_t ver, uint64_t serial, uint64_t img, void *im, uint64_t v) {
    vsm_ent *m = vsm_find(t, id, dim, st);
    if (!m) { vsm_ent *s = vsm_set(t, id, dim, st); m = &s[0];
        for (int w = 0; w < VSM_WAYS; w++) { if (!s[w].id) { m = &s[w]; break; } if (s[w].used < m->used) m = &s[w]; }
        if (m->id) vsm_evict_note(t, m); }
    *m = (vsm_ent){id, st, dim, 0, ver, serial, img, ++t->tick, im, v}; t->puts++;
    vsm_forget_ev(t, id, dim, st);
}
static inline void vsm_drop(vsm_tab *t, int id, uint8_t dim, int st) {   // the last resolve could not be kept: marked, so the next miss is "dropped"
    vsm_ent *m = vsm_find(t, id, dim, st);
    if (!m) { vsm_ent *s = vsm_set(t, id, dim, st); m = &s[0]; for (int w = 0; w < VSM_WAYS; w++) { if (!s[w].id) { m = &s[w]; break; } if (s[w].used < m->used) m = &s[w]; }
        if (m->id) vsm_evict_note(t, m); }
    *m = (vsm_ent){id, st, dim, 1, 0, 0, 0, ++t->tick, NULL, 0}; vsm_forget_ev(t, id, dim, st);
}
