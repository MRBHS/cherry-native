// EVOLVED: 286 item 7 — a write fault's release run (dm/gfx/nvn/nvn_wprun.h): with DM_TEX_WP_RUN=1 a fault anywhere in a 12 MiB texture releases exactly its pages (one
// fault where the 285 run of 1 MiB each way took 6), never the protected texture next to it; with 0 the 285 run (capped, across texture bounds)
#include "../../gfx/nvn/nvn_wprun.h"
#include <stdio.h>
#include <string.h>
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
enum { NP = 8192 };
static _Atomic uint8_t st[NP], bnd[NP];
static void protect(uintptr_t p, uintptr_t q) { for (uintptr_t i = p; i <= q; i++) atomic_store(&st[i], 1); atomic_store(&bnd[p], 1); if (q + 1 < NP) atomic_store(&bnd[q + 1], 1); }
int main(void) {
    int bad = 0; uintptr_t cap = 256, hard = 16384;
    protect(100, 3171);   // texture A: 3,072 pages (12 MiB)
    protect(3172, 3299);  // texture B right after it
    uintptr_t s = 2000, e = 2000; wpr_run(st, bnd, NP, 2000, 1, cap, hard, &s, &e);
    CHECK(s == 100 && e == 3171, "whole: %zu-%zu, want 100-3171", (size_t)s, (size_t)e);
    CHECK(wpr_avoided(e - s + 1, cap) == 5, "avoided %llu, want 5", (unsigned long long)wpr_avoided(e - s + 1, cap));
    s = e = 3200; wpr_run(st, bnd, NP, 3200, 1, cap, hard, &s, &e); CHECK(s == 3172 && e == 3299, "B: %zu-%zu", (size_t)s, (size_t)e);
    s = e = 2000; wpr_run(st, bnd, NP, 2000, 0, cap, hard, &s, &e); CHECK(s == 2000 - cap && e == 2000 + cap, "285 run: %zu-%zu", (size_t)s, (size_t)e);
    s = e = 3150; wpr_run(st, bnd, NP, 3150, 0, cap, hard, &s, &e); CHECK(e > 3171, "285 run should cross into B (%zu)", (size_t)e);
    // released pages break a run: a fault after part of A was written releases what is left on its side
    for (uintptr_t i = 1000; i < 1010; i++) atomic_store(&st[i], 0);
    s = e = 2000; wpr_run(st, bnd, NP, 2000, 1, cap, hard, &s, &e); CHECK(s == 1010 && e == 3171, "after a partial release: %zu-%zu", (size_t)s, (size_t)e);
    // no marks: the hard bound
    memset((void *)bnd, 0, sizeof bnd); for (uintptr_t i = 0; i < NP; i++) atomic_store(&st[i], 1);
    s = e = 4000; wpr_run(st, bnd, NP, 4000, 1, cap, 100, &s, &e); CHECK(s == 3900 && e == 4100, "hard bound: %zu-%zu", (size_t)s, (size_t)e);
    if (bad) { fprintf(stderr, "t_android_wprun: FAIL (%d)\n", bad); return 1; }
    printf("t_android_wprun: ok\n"); return 0;
}
