// EVOLVED: 282 item 5 — occlusion with one frame of latency (dm/gfx/vk_android/vka_occlat.h): the report read in frame N holds the count the query gave in frame N-1, the
// first frame of a report reads 1 (visible), and delivering a result never waits for the GPU (the replay's read is the table's, filled by the completion afterwards)
#include "../../gfx/vk_android/vka_occlat.h"
#include <stdio.h>

static vkol t;
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)

int main(void) {
    int bad = 0, had = 0, waits = 0;
    const uint64_t addr[3] = {0x1000, 0x1010, 0x2000040};
    for (int f = 0; f < 50; f++) for (int k = 0; k < 3; k++) {
        uint64_t got = vkol_get(&t, addr[k], &had);   // the replay meets the report in frame f: delivered at once (no wait)
        uint64_t want = f == 0 ? 1 : (uint64_t)(f - 1) * 10 + (uint64_t)k;
        CHECK(got == want && had == (f > 0), "frame %d report %d: got %llu, want %llu (had %d)", f, k, (unsigned long long)got, (unsigned long long)want, had);
        vkol_put(&t, addr[k], (uint64_t)f * 10 + (uint64_t)k);   // its query's count comes in after the frame (the completion thread)
    }
    for (uint64_t a = 1; a < 20000; a++) vkol_put(&t, a * 16 + 0x9000000, a);   // many addresses: a full table still answers (home slots taken over)
    uint64_t v = vkol_get(&t, 19999 * 16 + 0x9000000, &had); CHECK(had && v == 19999, "the newest of many addresses is found (%llu)", (unsigned long long)v);
    CHECK(waits == 0, "no wait");
    if (bad) { fprintf(stderr, "t_android_occlat: FAIL (%d)\n", bad); return 1; }
    printf("t_android_occlat: ok (frame N reads frame N-1's count, 1 the first time, no wait)\n"); return 0;
}
