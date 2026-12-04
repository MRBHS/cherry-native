// EVOLVED: 273 — DM_VK_UB_BATCH (../vk_android/vka_ubbatch.h), §7.2's "other records" optimization, and its synthetic benchmark. A model of a command list's inline
// uniform updates outside passes: every update's bytes must be visible to every later reader, and two overlapping updates must land in list order; the model checks
// both over 20,000 random lists (a reader sees the last write; no overlapping pair is left without a barrier between them). The benchmark: a frame shaped like the 272
// logs' (about 1,850 updates between passes, in runs of 1-12 to distinct constant buffers, 4 draws after each run) counts the barriers recorded off and on, and times the decision itself
#include "../vk_android/vka_ubbatch.h"
#include <stdio.h>
#include <time.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static unsigned rng = 273; static unsigned rnd(void) { rng = rng * 1103515245u + 12345u; return rng >> 8; }

typedef struct { int ub; uint64_t dst, n; } op;   // ub 0: another record (a draw: reads everything)
// Barriers recorded; *bad: an overlapping pair with no barrier between, or a reader before a barrier after a write
static int replay(const op *o, int n, int on, int *bad) {
    vkub_run r = {0}; int bars = 0, pend = 0; uint64_t plo[256], phi[256]; int np = 0; *bad = 0;
    for (int i = 0; i < n; i++) {
        if (!o[i].ub) { if (pend) (*bad)++; continue; }   // a reader with an update not yet ordered before it
        for (int k = 0; k < np; k++) if (o[i].dst < phi[k] && plo[k] < o[i].dst + o[i].n) (*bad)++;   // WAW with no barrier between
        int nub = i + 1 < n && o[i + 1].ub;
        if (vkub_defer(on, &r, o[i].dst, o[i].n, nub, nub ? o[i + 1].dst : 0, nub ? o[i + 1].n : 0)) { pend = 1; if (np < 256) { plo[np] = o[i].dst; phi[np++] = o[i].dst + o[i].n; } }
        else { bars++; pend = 0; np = 0; }
    }
    return bars;
}

int main(void) {
    static op o[4096]; int bad, n;
    // the cases
    op a[] = {{1, 0, 256}, {1, 256, 256}, {1, 512, 256}, {0, 0, 0}};
    CHECK(replay(a, 4, 1, &bad) == 1 && !bad, "a run of 3 disjoint updates: one barrier");
    CHECK(replay(a, 4, 0, &bad) == 3 && !bad, "off: one each");
    op b[] = {{1, 0, 256}, {1, 128, 256}, {0, 0, 0}};
    CHECK(replay(b, 3, 1, &bad) == 2 && !bad, "an overlap: the barrier between them");
    op c[] = {{1, 0, 64}, {0, 0, 0}, {1, 64, 64}};
    CHECK(replay(c, 3, 1, &bad) == 2 && !bad, "another record between: its barrier first");
    // random lists
    int badsum = 0;
    for (int t = 0; t < 20000; t++) {
        n = 2 + (int)(rnd() % 80);
        for (int i = 0; i < n; i++) o[i] = rnd() % 4 ? (op){1, (uint64_t)(rnd() % 64) * 64, 64 + (uint64_t)(rnd() % 4) * 64} : (op){0, 0, 0};
        replay(o, n, 1, &bad); badsum += bad;
    }
    CHECK(!badsum, "random lists: %d ordering errors", badsum);
    // the benchmark
    n = 0; uint64_t cb = 0;
    while (n < 3000) { int run = 1 + (int)(rnd() % 12); for (int k = 0; k < run && n < 4000; k++) { o[n++] = (op){1, cb, 256}; cb += 256; } for (int d = 0; d < 4 && n < 4000; d++) o[n++] = (op){0, 0, 0}; }
    int ups = 0; for (int i = 0; i < n; i++) ups += o[i].ub;
    int off = replay(o, n, 0, &bad), on = replay(o, n, 1, &bad);
    struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0); volatile int sink = 0; for (int it = 0; it < 200; it++) sink += replay(o, n, 1, &bad); clock_gettime(CLOCK_MONOTONIC, &t1);
    double us = ((t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec)) / 1e3 / 200;
    CHECK(on < off && !bad, "fewer barriers (%d of %d)", on, off);
    printf("uniform update batch: %d checks, %d failed; synthetic frame of %d updates: barriers %d -> %d (%.0f%% fewer), the decision %.1f us a frame\n",
           checks, fails, ups, off, on, 100.0 * (off - on) / off, us);
    return fails != 0;
}
