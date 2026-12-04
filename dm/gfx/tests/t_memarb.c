// EVOLVED: 273 — §13.4, the memory arbiter (../vk_android/vka_memarb.h): the give-back order and the hysteresis. Under 90 % nothing; from 90 % idle staging and free
// blocks; from 97 % dead render targets too; after a peak it stays pressed until 60 readings in a row are under 90 % (a dip and a return to 92 % restart the count);
// a level only rises while pressed (97 % then 93 % keeps all three); no budget, nothing. Then a usage trace like a long run with a loading peak: the arbiter's
// actions over it are counted and every reading at or past 90 % gives something back
#include "../vk_android/vka_memarb.h"
#include <stdio.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    vkma s = {0}; const uint64_t B = 1000;
    CHECK(vkma_step(&s, 500, B) == 0, "50%%: nothing");
    CHECK(vkma_step(&s, 900, B) == (VKMA_STAGING | VKMA_BLOCKS), "90%%: staging and blocks");
    CHECK(vkma_step(&s, 970, B) == (VKMA_STAGING | VKMA_BLOCKS | VKMA_DEAD_RT), "97%%: and dead targets");
    CHECK(vkma_step(&s, 930, B) == (VKMA_STAGING | VKMA_BLOCKS | VKMA_DEAD_RT), "back to 93%%: the level stays");
    int k; for (k = 0; k < 59; k++) CHECK(vkma_step(&s, 500, B) != 0, "calm reading %d: still pressed", k + 1);
    CHECK(vkma_step(&s, 500, B) == 0, "the 60th calm reading: calm");
    vkma t = {0}; vkma_step(&t, 920, B); for (k = 0; k < 30; k++) vkma_step(&t, 500, B);
    CHECK(vkma_step(&t, 920, B) != 0 && t.calm == 0, "a return to 92%% restarts the count");
    for (k = 0; k < 59; k++) vkma_step(&t, 500, B);
    CHECK(t.level == 1, "59 calm readings after it: still pressed");
    vkma z = {0}; CHECK(vkma_step(&z, 999, 0) == 0, "no budget: nothing");
    // a trace: 200 readings at 60 %, a loading peak climbing to 98 %, then 70 %
    vkma r = {0}; int acts = 0, missed = 0, dead = 0;
    for (int i = 0; i < 600; i++) {
        uint64_t u = i < 200 ? 600 : i < 230 ? 600 + (uint64_t)(i - 200) * 13 : i < 260 ? 980 : 700;
        int a = vkma_step(&r, u, B); acts += a != 0; dead += (a & VKMA_DEAD_RT) != 0;
        if (u >= 900 && !(a & VKMA_STAGING)) missed++;
    }
    CHECK(!missed, "every reading at or past 90%% gives back (%d missed)", missed);
    CHECK(r.level == 0 && acts > 0 && dead > 0, "the trace: %d readings acted, %d with dead targets, calm at the end", acts, dead);
    printf("memory arbiter: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
