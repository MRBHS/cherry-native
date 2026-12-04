// EVOLVED: 287 item 2 — the protection shadow (vka_mem.c, DM_VK_PROT_SHADOW), free of Vulkan for the host test t_android_protshadow.
// One signed byte per page of the guest block: the protection the host's own calls left there (PROT_* bits), PS_UNMAPPED, or PS_UNKNOWN. Every call this library makes
// over the block writes it after the system call: the mmap / munmap / mprotect / mremap wrappers (the dirty tracker's mprotect, its fault handler's included: atomic stores
// only, async-signal-safe), the swaps' unmarked calls (sw_mprotect, sw_mmap_fixed), and the Vulkan driver's own maps and frees, which this library does not see, mark their
// range unknown (and a placed map that succeeded, read-write). A placement reads its runs from here when every page is known; a range with an unknown page is read
// from the text (/proc/self/maps, as 286) and the shadow seeded with the answer
#pragma once
#include <stdatomic.h>
#include <stdint.h>
#include <stddef.h>
enum { PS_UNMAPPED = -1, PS_UNKNOWN = -2 };
typedef struct { int8_t _Atomic *pg; uintptr_t lo, hi; unsigned shift; } ps_tab;
typedef struct { uintptr_t lo, hi; int prot; } ps_run;
static inline void ps_set(ps_tab *t, uintptr_t a, size_t n, int prot) {
    if (!t->pg || !n) return;
    uintptr_t lo = a > t->lo ? a : t->lo, hi = a + n < t->hi ? a + n : t->hi;
    for (uintptr_t x = lo; x < hi; x += (uintptr_t)1 << t->shift) atomic_store_explicit(&t->pg[(x - t->lo) >> t->shift], (int8_t)prot, memory_order_relaxed);
}
// [lo, hi) as runs of one protection (PS_UNMAPPED for unmapped); -1 = a page is unknown (or the range is outside the table), 0 = more than max runs
static inline int ps_runs(const ps_tab *t, uintptr_t lo, uintptr_t hi, ps_run *out, int max) {
    if (!t->pg || lo < t->lo || hi > t->hi || hi <= lo) return -1;
    int n = 0; uintptr_t pg = (uintptr_t)1 << t->shift;
    for (uintptr_t x = lo; x < hi;) {
        int p = atomic_load_explicit(&t->pg[(x - t->lo) >> t->shift], memory_order_relaxed);
        if (p == PS_UNKNOWN) return -1;
        uintptr_t e = (x & ~(pg - 1)) + pg; if (e > hi) e = hi;
        if (n && out[n - 1].prot == p && out[n - 1].hi == x) out[n - 1].hi = e; else { if (n == max) return 0; out[n++] = (ps_run){x, e, p}; }
        x = e;
    }
    return n;
}
// The first run where a and b differ (-1: the same)
static inline int ps_diff(const ps_run *a, int na, const ps_run *b, int nb) {
    int d = 0; while (d < na && d < nb && a[d].lo == b[d].lo && a[d].hi == b[d].hi && a[d].prot == b[d].prot) d++;
    return d < na || d < nb ? d : -1;
}
