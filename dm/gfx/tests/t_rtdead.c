// EVOLVED: 273 — DM_NVN_RT_DEAD (../vk_android/vka_rtdead.h): which GPU-written images are dead. Two render targets sharing storage, the second drawn after the first's last
// use: the first goes once idle for VKRD_IDLE frames, never earlier, never while held, never one the CPU filled, never when the other was written before its last use; a
// partial overlap counts; disjoint images never; and 20,000 random caches are checked against a brute-force pairwise rule
#include "../vk_android/vka_rtdead.h"
#include <stdio.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint64_t rng = 273; static uint64_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

int main(void) {
    uint8_t d[64];
    vkrd_img a[2] = {{0x1000, 0x9000, 100, 90, 1, 0}, {0x1000, 0x9000, 400, 400, 1, 0}};   // b drew at 400 over a, last used at 100
    CHECK(vkrd_dead(a, 2, 500, d) == 1 && d[0] && !d[1], "a, drawn over after its last use and idle, goes");
    CHECK(vkrd_dead(a, 2, 250, d) == 0, "not before %d idle frames", VKRD_IDLE);
    a[0].held = 1; CHECK(vkrd_dead(a, 2, 500, d) == 0, "held: stays"); a[0].held = 0;
    a[0].gpu = 0; CHECK(vkrd_dead(a, 2, 500, d) == 0, "CPU-filled (its storage is its content): stays"); a[0].gpu = 1;
    a[1].wr = 80; a[1].last = 80; CHECK(vkrd_dead(a, 2, 500, d) == 1 && !d[0] && d[1], "the other wrote before a's last use: a's content is the newer, the other goes"); a[1].wr = 400; a[1].last = 400;
    a[1].lo = 0x8000; a[1].hi = 0x20000; CHECK(vkrd_dead(a, 2, 500, d) == 1 && d[0], "a partial overlap counts");
    a[1].lo = 0x9000; CHECK(vkrd_dead(a, 2, 500, d) == 0, "disjoint: never");
    int bad = 0;
    for (int t = 0; t < 20000; t++) {
        int n = 2 + (int)(rnd() % 12); vkrd_img v[16]; uint64_t frame = 1000;
        for (int i = 0; i < n; i++) { uint64_t lo = (rnd() % 64) * 0x1000; v[i] = (vkrd_img){lo, lo + (1 + rnd() % 16) * 0x1000, 1 + rnd() % 1000, rnd() % 1000, (int)(rnd() % 4 != 0), (int)(rnd() % 8 == 0)}; }
        vkrd_dead(v, n, frame, d);
        for (int i = 0; i < n; i++) {
            int over = 0; for (int j = 0; j < n; j++) if (j != i && v[j].lo < v[i].hi && v[i].lo < v[j].hi && v[j].wr > v[i].last) over = 1;
            int want = over && v[i].gpu && !v[i].held && v[i].last && frame >= v[i].last + VKRD_IDLE;
            if (want != d[i]) bad++;
        }
    }
    CHECK(!bad, "random caches: %d images differ from the pairwise rule", bad);
    printf("dead render targets: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
