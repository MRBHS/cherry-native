// EVOLVED: 288 part A — when the host may read the /proc files that walk every mapping of the process (smaps_rollup, smaps, maps). Each such read holds the address
// space's lock for the whole walk (~35,000 mappings here), and the GPU driver's own memory calls wait for it: 287 read smaps_rollup twice in every pace window (the
// "memory:" line) and frames of 60-80 ms of GPU came every 5.0 s. Free of the system for the host test t_android_procread.
// - the pace window: the RSS from /proc/self/statm (mm counters, no walk); smaps_rollup's split once, at the first window, then only with DM_VK_MEM_DIAG=1 and at
//   most every 60 s (pr_split_due);
// - the maps thread (vka_mem.c maps_tick: the count of mappings for the dirty tracker's budget and the compaction): a scan every DM_VK_MAPS_PERIOD_S (60 since 288;
//   5 before), sooner only when the mappings can have grown: the dirty tracker made over 20,000 more protection calls (a load: ~250 a second in gameplay would not) or over 64 placements were made since the last
//   scan (pr_scan_due; checked every second from counters, no read);
// - the [mem] rss thread (smaps): at the first frame, then every DM_MEM_RSSLOG seconds only with DM_VK_MEM_DIAG=1 (pr_rss_period)
#pragma once
#include <stdint.h>
#include <stdlib.h>
static inline int pr_split_due(int diag, int first_done, uint64_t now_ns, uint64_t last_ns) {
    if (!first_done) return 1;
    return diag && (!last_ns || now_ns - last_ns >= 60000000000ull);
}
static inline int pr_scan_due(uint64_t now_ns, uint64_t last_ns, uint64_t period_s, uint64_t mp_calls, uint64_t mp_calls0, uint64_t places, uint64_t places0) {
    return now_ns - last_ns >= period_s * 1000000000ull || mp_calls - mp_calls0 > 20000 || places - places0 > 64;
}
static inline int pr_rss_period(int diag, const char *env) { int p = env && *env ? (int)strtol(env, NULL, 10) : 60; return diag ? p : 0; }
