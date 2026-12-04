// EVOLVED: 288 part A — the /proc reads that walk every mapping (dm/gfx/vk_android/vka_procread.h), counted as "opens" over a simulated hour of 5 s pace windows:
// with DM_VK_MEM_DIAG=0 the window opens smaps_rollup once (the first window) and the rss thread never reads smaps after the first frame; with 1, smaps_rollup at most
// every 60 s; the maps thread scans every 60 s when nothing grows, sooner when protections or placements pile up
#include <stdlib.h>
#include "../../gfx/vk_android/vka_procread.h"
#include <stdio.h>
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
static int opens_smaps_rollup, opens_maps;
int main(void) {
    int bad = 0; const uint64_t S = 1000000000ull;
    for (int diag = 0; diag < 2; diag++) {
        opens_smaps_rollup = 0; int first = 0; uint64_t last = 0;
        for (uint64_t t = 5 * S; t <= 3600 * S; t += 5 * S) if (pr_split_due(diag, first, t, last)) { opens_smaps_rollup++; first = 1; last = t; }
        if (!diag) CHECK(opens_smaps_rollup == 1, "diag 0: smaps_rollup opened %d times in an hour of windows (want 1)", opens_smaps_rollup);
        else CHECK(opens_smaps_rollup >= 55 && opens_smaps_rollup <= 61, "diag 1: %d opens (at most one a minute)", opens_smaps_rollup);
    }
    CHECK(pr_rss_period(0, NULL) == 0 && pr_rss_period(0, "60") == 0 && pr_rss_period(1, NULL) == 60, "rss thread period");
    // the maps thread: an hour of gameplay (~250 protection calls a second: no early scan), then a load that makes protections
    uint64_t last = 0, c0 = 0, p0 = 0, calls = 0, places = 0;
    for (uint64_t t = 1 * S; t <= 3600 * S; t += S) if ((calls += 250), pr_scan_due(t, last, 60, calls, c0, places, p0)) { opens_maps++; last = t; c0 = calls; p0 = places; }
    CHECK(opens_maps >= 59 && opens_maps <= 61, "idle: %d scans in an hour (want one a minute; 5 s gave 720)", opens_maps);
    int before = opens_maps;
    for (uint64_t t = 3601 * S; t <= 3620 * S; t += S) { calls += 15000; if (pr_scan_due(t, last, 60, calls, c0, places, p0)) { opens_maps++; last = t; c0 = calls; p0 = places; } }
    CHECK(opens_maps - before >= 9, "a load of protections did not bring scans sooner (%d in 20 s)", opens_maps - before);
    if (bad) { fprintf(stderr, "t_android_procread: FAIL (%d)\n", bad); return 1; }
    printf("t_android_procread: ok\n"); return 0;
}
