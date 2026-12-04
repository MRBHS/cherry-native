// EVOLVED: 285 item 7 — the storage view memo with Ocarina of Time's shape of use (dm/gfx/vk_android/vka_vsmemo.h): 50 keys (IDs, dims and flags varied) looked up in a
// loop of 100 "frames": above 95 % hits and no eviction; and, after 200,000 distinct keys went through (284's bitmap saturated), a key never kept misses as "empty",
// not "evicted"
#include "../../gfx/vk_android/vka_vsmemo.h"
#include <stdio.h>

#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
static vsm_tab t;

int main(void) {
    int bad = 0, img = 1; struct { int id; uint8_t dim; int st; } k[50];
    for (int i = 0; i < 50; i++) { k[i].id = 300 + i * 37 + (i % 7) * 4096; k[i].dim = (uint8_t)(1 + i % 4); k[i].st = i % 3 == 0 ? 1 : 3; }   // (storage, or storage read-only)
    uint64_t hit = 0, miss = 0, ev0 = t.evictions, evm = 0;
    for (int f = 0; f < 100; f++) for (int i = 0; i < 50; i++) {
        vsm_ent *m = vsm_find(&t, k[i].id, k[i].dim, k[i].st);
        if (vsm_hit(m, 1, (uint64_t)k[i].id, &img, 7)) { vsm_touch(&t, m); hit++; continue; }
        miss++; if (vsm_miss_kind(&t, m, k[i].id, k[i].dim, k[i].st) == VSM_MISS_EVICTED) evm++;
        vsm_put(&t, k[i].id, k[i].dim, k[i].st, 1, (uint64_t)k[i].id, 7, &img, 1000u + (unsigned)i);
    }
    double rate = 100.0 * (double)hit / (double)(hit + miss);
    CHECK(rate > 95.0, "50 keys x 100 frames: hit %.1f %% (above 95 expected)", rate);
    CHECK(t.evictions - ev0 == 0 && evm == 0, "50 keys x 100 frames: %llu evictions, %llu misses named evicted (0 expected)", (unsigned long long)(t.evictions - ev0), (unsigned long long)evm);
    int used = 0, sets = 0; vsm_stats(&t, &used, &sets); CHECK(used == 50, "50 entries in use (%d)", used);
    // 200,000 distinct keys through the table, then one never kept: empty
    for (int id = 100000; id < 300000; id++) vsm_put(&t, id, 1, 1, 1, (uint64_t)id, 7, &img, 1);
    int never = 999999; CHECK(vsm_miss_kind(&t, vsm_find(&t, never, 2, 1), never, 2, 1) == VSM_MISS_EMPTY, "a key never kept after 200,000 others: empty, not evicted");
    // a key pushed out of its set just now (four others of its set after it): evicted
    { int ks[5], n = 0; uint32_t s0 = vsm_hash(400000, 1, 1) % VSM_SETS; for (int id = 400000; n < 5; id++) if (vsm_hash(id, 1, 1) % VSM_SETS == s0) ks[n++] = id;
      for (int i = 0; i < 5; i++) vsm_put(&t, ks[i], 1, 1, 1, (uint64_t)ks[i], 7, &img, 1);
      CHECK(vsm_miss_kind(&t, vsm_find(&t, ks[0], 1, 1), ks[0], 1, 1) == VSM_MISS_EVICTED, "a key pushed out: evicted"); }
    if (bad) { fprintf(stderr, "t_android_vsmemo50: FAIL (%d)\n", bad); return 1; }
    printf("t_android_vsmemo50: ok (hit %.1f %%, 0 evictions)\n", rate); return 0;
}
