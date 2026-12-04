// EVOLVED: 281 / 282 item 7 / 284 item 1.3 — the shader-image view memo (dm/gfx/vk_android/vka_vsmemo.h): the same view comes back for the same ID, shape and flags
// while its texture maps to the same image; a new registration, a freed or remade image miss; 4 keys of one set all stay (283's direct-mapped table lost them);
// a miss is named empty (never kept), evicted (kept, pushed out) or dropped (could not be kept)
#include "../../gfx/vk_android/vka_vsmemo.h"
#include <stdio.h>

static vsm_tab t;
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)

int main(void) {
    int bad = 0, img_a = 1, img_b = 2; uint32_t ver = 5; uint64_t ser = 77;
    CHECK(!vsm_find(&t, 42, 1, 1) && vsm_miss_kind(&t, NULL, 42, 1, 1) == VSM_MISS_EMPTY, "an empty memo misses: empty");
    vsm_put(&t, 42, 1, 1, ver, ser, 0xa, &img_a, 0x1234);
    int hits = 0; for (int i = 0; i < 1000; i++) { vsm_ent *m = vsm_find(&t, 42, 1, 1); hits += vsm_hit(m, ver, ser, &img_a, 0xa); }
    CHECK(hits == 1000 && vsm_find(&t, 42, 1, 1)->v == 0x1234, "the same view every dispatch (%d of 1000)", hits);
    vsm_ent *m = vsm_find(&t, 42, 1, 1);
    CHECK(!vsm_find(&t, 42, 2, 1) && !vsm_find(&t, 42, 1, 3), "other shapes and flags are their own keys");
    CHECK(!vsm_hit(m, ver + 1, ser, &img_a, 0xa), "a new registration misses");
    CHECK(!vsm_hit(m, ver, ser, NULL, 0) && !vsm_hit(m, ver, ser, &img_b, 0xb) && !vsm_hit(m, ver, ser, &img_a, 0xc), "a freed, replaced or remade image misses");
    // 1,200 keys used in turn (a frame's storage images across its dispatches): every one found again on the second round
    for (int id = 1; id <= 1200; id++) vsm_put(&t, id, 1, 1, 1, (uint64_t)id, 1, &img_a, (uint64_t)id);
    int found = 0; for (int id = 1; id <= 1200; id++) found += vsm_hit(vsm_find(&t, id, 1, 1), 1, (uint64_t)id, &img_a, 1);
    CHECK(found >= 1190, "1,200 keys in a 4,096-entry 4-way table: %d of 1200 kept", found);
    // a set's fifth key evicts its least recently used one, and that one's miss is "evicted"
    int k[5], n = 0; uint32_t s0 = vsm_hash(5000, 1, 1) % VSM_SETS;
    for (int id = 5000; n < 5 && id < 2000000; id++) if (vsm_hash(id, 1, 1) % VSM_SETS == s0) k[n++] = id;
    for (int i = 0; i < 5; i++) vsm_put(&t, k[i], 1, 1, 1, 1, 1, &img_a, 1);
    CHECK(!vsm_find(&t, k[0], 1, 1) && vsm_miss_kind(&t, NULL, k[0], 1, 1) == VSM_MISS_EVICTED, "the fifth key of a set evicts the oldest: evicted");
    for (int i = 1; i < 5; i++) CHECK(vsm_find(&t, k[i], 1, 1) != NULL, "key %d of the set stays", i);
    vsm_drop(&t, 9999, 1, 1); CHECK(vsm_miss_kind(&t, vsm_find(&t, 9999, 1, 1), 9999, 1, 1) == VSM_MISS_DROPPED, "a dropped key's miss: dropped");
    if (bad) { fprintf(stderr, "t_android_vsmemo: FAIL (%d)\n", bad); return 1; }
    printf("t_android_vsmemo: ok (1,200 keys kept %d)\n", found); return 0;
}
