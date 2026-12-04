// EVOLVED: 289 part D — the ranges that have or had file-backed pieces (DM_MEM_FILEBACK_KINDS, vka_mem.c fb_pool). The file-backed swaps map with raw system calls
// (vka_fileback.h vkfb_mmap MAP_SHARED | MAP_FIXED, vkfb_mremap_to, punch), which the mmap / mremap wrappers that keep the protection shadow never see, and a page of
// a shared file mapping that the kernel dropped after writeback reads as untouched in /proc/self/pagemap. So for any range that overlaps one of these: the protection
// shadow does not answer (/proc/self/maps does) and DM_VK_POOL_SKIP_ZERO copies every page. Kept for the run (a range that was file-backed once stays excluded:
// "recently" never expires); merged, at most FBEVER_MAX ranges, then one range from the lowest to the highest. Free of the NDK: dm/host/tests/t_android_fbever.c
#pragma once
#include <stdint.h>
#define FBEVER_MAX 64
typedef struct { uintptr_t lo[FBEVER_MAX], hi[FBEVER_MAX]; int n; } fbever;
static inline void fbever_add(fbever *s, uintptr_t lo, uintptr_t hi) {
    if (hi <= lo) return;
    for (int i = 0; i < s->n; i++) if (s->lo[i] <= hi && lo <= s->hi[i]) {   // overlapping or touching: merged
        if (lo < s->lo[i]) s->lo[i] = lo; if (hi > s->hi[i]) s->hi[i] = hi; return; }
    if (s->n < FBEVER_MAX) { s->lo[s->n] = lo; s->hi[s->n] = hi; s->n++; return; }
    uintptr_t a = lo, b = hi; for (int i = 0; i < s->n; i++) { if (s->lo[i] < a) a = s->lo[i]; if (s->hi[i] > b) b = s->hi[i]; }
    s->lo[0] = a; s->hi[0] = b; s->n = 1;   // (full: one range over all of them; it can only exclude more)
}
static inline int fbever_overlaps(const fbever *s, uintptr_t lo, uintptr_t hi) {
    for (int i = 0; i < s->n; i++) if (s->lo[i] < hi && lo < s->hi[i]) return 1;
    return 0;
}