// EVOLVED: 286 item 5 — the storage view memo keyed by the image (dm/gfx/vk_android/vka_vsmemo2.h): 40 images bound as storage under new texture IDs every frame for 300
// frames hit over 95 % (the 285 key by ID: none); another view of the same image (format, dimension, storage flags), a remade VkImage or another serial misses
#include "../../gfx/vk_android/vka_vsmemo2.h"
#include "../../gfx/vk_android/vka_vsmemo.h"
#include <stdio.h>
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
static vs2_tab T; static vsm_tab O;
typedef struct { uint32_t format, target, w, h, levels; } desc;   // the registration's view fields (a stand-in for the texture descriptor and view)
static vs2_key key(int img, const desc *d, uint8_t dim, int st) {
    vs2_key k = {0x10000 + (uint64_t)img * 64, 0x5000 + (uint64_t)img, 100 + (uint64_t)img, 0, 0, dim, st}; vs2_hash(d, sizeof *d, &k.h1, &k.h2); return k;
}
int main(void) {
    int bad = 0; uint64_t hit = 0, look = 0, ohit = 0; int next_id = 1;
    desc d[40]; for (int i = 0; i < 40; i++) d[i] = (desc){0x25, 1, 256u << (i % 3), 256, 1};
    for (int f = 0; f < 300; f++) for (int i = 0; i < 40; i++) {
        int id = next_id++;   // a new texture ID every frame for the same image
        vs2_key k = key(i, &d[i], 2, 1); vs2_ent *m = vs2_find(&T, &k); look++;
        if (m) hit++; else vs2_put(&T, &k, 0x777000 + (uint64_t)i, id);
        vsm_ent *om = vsm_find(&O, id, 2, 1); if (vsm_hit(om, 1, 100 + (uint64_t)i, (void *)(uintptr_t)1, 1)) ohit++; else vsm_put(&O, id, 2, 1, 1, 100 + (uint64_t)i, 1, (void *)(uintptr_t)1, 1);
    }
    double pct = 100.0 * (double)hit / (double)look;
    CHECK(pct > 95.0, "same images, new IDs: %.1f %% hits", pct);
    CHECK(ohit == 0, "the 285 key hit %llu times (expected none)", (unsigned long long)ohit);
    vs2_key k = key(3, &d[3], 2, 1); CHECK(vs2_find(&T, &k) != NULL, "kept image 3 missing");
    desc d2 = d[3]; d2.format = 0x26; vs2_key k2 = key(3, &d2, 2, 1); CHECK(!vs2_find(&T, &k2), "another view format hit");
    vs2_key k3 = key(3, &d[3], 3, 1); CHECK(!vs2_find(&T, &k3), "another dimension hit");
    vs2_key k4 = key(3, &d[3], 2, 3); CHECK(!vs2_find(&T, &k4), "other storage flags hit");
    vs2_key k5 = k; k5.img++; CHECK(!vs2_find(&T, &k5), "a remade VkImage hit");
    vs2_key k6 = k; k6.serial++; CHECK(!vs2_find(&T, &k6), "another serial hit");
    vs2_forget_image(&T, k.im); CHECK(!vs2_find(&T, &k), "a destroyed image hit");
    printf("t_android_vsmemo2: %.1f %% hits (%llu of %llu), evictions %llu; the 285 key: %llu hits\n", pct, (unsigned long long)hit, (unsigned long long)look, (unsigned long long)T.evictions, (unsigned long long)ohit);
    if (bad) { fprintf(stderr, "t_android_vsmemo2: FAIL (%d)\n", bad); return 1; }
    printf("t_android_vsmemo2: ok\n"); return 0;
}
