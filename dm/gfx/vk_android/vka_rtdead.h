// EVOLVED: 273 — DM_NVN_RT_DEAD (seedds/nxnative's dead shared render targets, own_alias_dead_locked on Metal, written again for this cache): a GPU-written image whose storage
// another image drew over after its own last use, and that has not been used for VKRD_IDLE frames, holds content no texture can show any more: the memory is the other
// image's now (on the Switch a read through the old texture sees the new bytes). It goes; a later binding makes it again from its storage, as a new texture is made.
// The decision over a cache's images, header-only for dm/gfx/tests/t_rtdead.c: dead[i] = 1 for each image to let go, the count returned. O(n log n + overlaps)
#pragma once
#include <stdint.h>
#include <stdlib.h>

enum { VKRD_IDLE = 180, VKRD_MAX = 256 };   // frames unused (3 s at 60 fps), images a pass at most
typedef struct { uint64_t lo, hi, last, wr; int gpu, held; } vkrd_img;   // storage [lo, hi); last use frame; last GPU write frame; GPU-written; something holds it

static const vkrd_img *vkrd_sort_base;
static int vkrd_cmp(const void *a, const void *b) { uint64_t x = vkrd_sort_base[*(const int *)a].lo, y = vkrd_sort_base[*(const int *)b].lo; return x < y ? -1 : x > y; }
static inline int vkrd_dead(const vkrd_img *v, int n, uint64_t frame, uint8_t *dead) {
    int *o = malloc(sizeof *o * (size_t)(n > 0 ? n : 1)), nd = 0;
    if (!o) return 0;
    for (int i = 0; i < n; i++) { o[i] = i; dead[i] = 0; }
    vkrd_sort_base = v; qsort(o, (size_t)n, sizeof *o, vkrd_cmp);
    for (int a = 0; a < n; a++) {
        const vkrd_img *x = &v[o[a]];
        for (int b = a + 1; b < n && v[o[b]].lo < x->hi; b++) {   // every overlapping pair once (sorted by start)
            const vkrd_img *y = &v[o[b]];
            if (y->wr > x->last) dead[o[a]] |= 1;   // y drew over x's memory after x's last use
            if (x->wr > y->last) dead[o[b]] |= 1;
        }
    }
    for (int i = 0; i < n; i++) {
        if (dead[i] && (!v[i].gpu || v[i].held || !v[i].last || frame < v[i].last + VKRD_IDLE || nd >= VKRD_MAX)) dead[i] = 0;
        nd += dead[i];
    }
    free(o); return nd;
}
