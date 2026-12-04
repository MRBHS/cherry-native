// EVOLVED: 286 item 4 — a dispatch's c0 through a memo of ways (vka_draw.c drv_seg, DM_VK_C0_MEMO), free of Vulkan for the host test t_android_c0memo.
// c0 (dmsh_abi.h) is one driver segment of DMSH_DRV_SIZE bytes bound as one uniform buffer: the compute stage's storage buffer rows, its uniform buffer rows, and the
// workgroup counts at DMSH_C0_DISPATCH (and DMSH_C0_DISPATCH_NVN2 for NVN2). The shader reads the counts from that same buffer, so they cannot be split from the rest
// into another binding without changing the shader ABI.
// - A direct dispatch: the CPU writes the counts with the rest; the filled bytes are compared in full with each way's (after the hash): equal, the way's span is bound.
// - An indirect dispatch: the GPU copies its counts into the span right before it (vka_dispatch: the settle barrier orders the dispatches before the copy, a barrier
//   orders the copy before the dispatch). So the part the GPU does not write is compared with the counts' bytes taken out (zeroed in the key), and an equal way's span is
//   bound again: the copy then overwrites the counts in that span after the earlier dispatches that read it are done, before this one reads it. A dispatch never reads
//   counts it did not copy: its own copy is recorded between the settle and it, into the very span it binds. Directs and indirects keep separate ways: a direct's
//   CPU-written counts are never overwritten by an indirect's copy.
#pragma once
#include <stdint.h>
#include <string.h>
#ifndef C0M_BYTES
#define C0M_BYTES 0xA00
#endif
enum { C0M_WAYS = 8 };
typedef struct { int valid; uint64_t h, used, span; uint8_t b[C0M_BYTES]; } c0m_way;
// The bytes compared: an indirect dispatch's counts zeroed (the GPU writes them); off / off2: DMSH_C0_DISPATCH / DMSH_C0_DISPATCH_NVN2 (off2 only with nvn2)
static inline void c0m_key(uint8_t *b, int ind, int nvn2, size_t off, size_t off2) { if (ind) { memset(b + off, 0, 12); if (nvn2) memset(b + off2, 0, 12); } }
static inline uint64_t c0m_hash(const uint8_t *b, size_t n) { uint64_t h = 1469598103934665603ull; for (size_t i = 0; i + 8 <= n; i += 8) { uint64_t x; memcpy(&x, b + i, 8); h = (h ^ x) * 1099511628211ull; } return h; }
// The way holding these bytes (-1: none); *lru: the way to fill on a miss (the first empty, else the least recently used)
static inline int c0m_find(c0m_way *w, int nw, const uint8_t *b, size_t n, uint64_t h, uint64_t *tick, int *lru) {
    *lru = 0;
    for (int i = 0; i < nw; i++) if (w[i].valid && w[i].h == h && !memcmp(w[i].b, b, n)) { w[i].used = ++*tick; return i; }
    for (int i = 0; i < nw; i++) { if (!w[i].valid) { *lru = i; break; } if (w[i].used < w[*lru].used) *lru = i; }
    return -1;
}
static inline void c0m_put(c0m_way *w, const uint8_t *b, size_t n, uint64_t h, uint64_t span, uint64_t *tick) { memcpy(w->b, b, n); w->h = h; w->span = span; w->valid = 1; w->used = ++*tick; }
