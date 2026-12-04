// EVOLVED: 285 item 6 — the driver segment memo's way choice and its miss classification (vka_draw.c drv_seg), for draws and dispatches alike: N ways a stage and bank,
// LRU, a stamp match served at once, else the fill's bytes compared in full with each way before one is reused. A miss of a dispatch is classified against the most
// recently used way: memo empty (nothing kept since the submission began: the memo goes with each submission's fence), the stamp and the bytes both changed, the
// bytes only (stamp off), with the first 8-byte word that differs (in c2: the handle slot). Free of Vulkan: dm/host/tests/t_android_segmemo.c checks it
#pragma once
#include <stdint.h>
#include <string.h>

enum { SEGM_EMPTY, SEGM_STAMP_ONLY, SEGM_BOTH, SEGM_BYTES_ONLY, SEGM_NK };   // STAMP_ONLY: the stamp changed and the bytes did not (served by the compare: a hit)
static const char *const segm_kind_name[SEGM_NK] = {"memo empty", "stamp only (served by bytes)", "stamp and bytes", "bytes only"};

// the way to fill: the first empty, else the least recently used
static inline int segm_lru(const int *valid, const uint64_t *used, int ways) {
    int lru = 0; for (int w = 0; w < ways; w++) { if (!valid[w]) return w; if (used[w] < used[lru]) lru = w; } return lru;
}
// a way whose bytes are the fill's (full compare after the hash), or -1
static inline int segm_bytes_match(const int *valid, const uint64_t *h, const uint8_t *const *bytes, int ways, uint64_t hh, const uint8_t *fill, size_t sz) {
    for (int w = 0; w < ways; w++) if (valid[w] && h[w] == hh && !memcmp(bytes[w], fill, sz)) return w; return -1;
}
static inline uint64_t segm_hash(const uint8_t *p, size_t sz) { uint64_t hh = 1469598103934665603ull; for (size_t i = 0; i + 8 <= sz; i += 8) { uint64_t x; memcpy(&x, p + i, 8); hh = (hh ^ x) * 1099511628211ull; } return hh; }
// a miss against the most recently used way (mru < 0: none kept): its kind and the first differing word (-1: none)
static inline int segm_classify(int mru, int key_same, const uint8_t *prev, const uint8_t *fill, size_t sz, int *word) {
    *word = -1; if (mru < 0) return SEGM_EMPTY;
    for (size_t i = 0; i + 8 <= sz; i += 8) if (memcmp(prev + i, fill + i, 8)) { *word = (int)(i / 8); break; }
    if (*word < 0) return SEGM_STAMP_ONLY;
    return key_same ? SEGM_BYTES_ONLY : SEGM_BOTH;
}
