// EVOLVED: 286 item 7 — the run of pages a write fault releases (nvn_dirty.c fault_run), free of the rest of the tracker for the host test t_android_wprun. Signal-safe:
// atomic loads over arrays the range owns, no lock, no allocation.
// st[p]: the page's state (1 = protected); bnd[p]: 1 when a protection (nvn_dirty_protect: one texture's pages, block-widened) started at page p or the page after one
// ended there. whole = 1 (DM_TEX_WP_RUN=1): the protected pages around f up to the protection's own bounds (the texture), at most hard pages each way (a bound that holds
// even with no marks: 64 MiB of 4 KiB pages); whole = 0: the 285 run, the protected pages around f up to cap pages each way (DM_DIRTY_FAULT_RUN_KB, 1024)
#pragma once
#include <stdatomic.h>
#include <stdint.h>
#include <stddef.h>
static inline void wpr_run(const _Atomic uint8_t *st, const _Atomic uint8_t *bnd, size_t np, uintptr_t f, int whole, uintptr_t cap, uintptr_t hard, uintptr_t *ps, uintptr_t *pe) {
    uintptr_t s = *ps, e = *pe, lim = whole ? hard : cap;
    if (whole && bnd) {
        while (s > 0 && *ps - s < lim && !atomic_load_explicit(&bnd[s], memory_order_relaxed) && atomic_load_explicit(&st[s - 1], memory_order_relaxed) == 1) s--;
        while (e + 1 < np && e - *pe < lim && !atomic_load_explicit(&bnd[e + 1], memory_order_relaxed) && atomic_load_explicit(&st[e + 1], memory_order_relaxed) == 1) e++;
    } else {
        while (s > 0 && *ps - s < lim && atomic_load_explicit(&st[s - 1], memory_order_relaxed) == 1) s--;
        while (e + 1 < np && e - *pe < lim && atomic_load_explicit(&st[e + 1], memory_order_relaxed) == 1) e++;
    }
    (void)f; *ps = s; *pe = e;
}
// The faults the 285 run would have taken for a release of n pages (each releasing at most 2 * cap + 1): the estimate of faults avoided is that less one
static inline uint64_t wpr_avoided(uint64_t n, uintptr_t cap) { uint64_t span = 2 * (uint64_t)cap + 1; return n > span ? (n + span - 1) / span - 1 : 0; }
