// EVOLVED: 273 — DM_NVN_ARENA_TRIM (../vk_android/vka_arenatrim.h): a model of vka_dev.c's scratch blocks. A peak of 4 submissions in flight makes 4 blocks of 16 MiB;
// then one block a submission is enough. Without the trim the 3 extra blocks stay idle for the whole run (inside the 64 MiB budget); with it they go once unused for
// VKAT_IDLE submissions, one idle block is always kept, and a block past the size or budget still goes at once either way
#include "../vk_android/vka_arenatrim.h"
#include <stdio.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef struct { uint64_t size, fence; int live, busy; } blk;
static int run(int trim, int subs, int *idle_end) {
    blk b[8] = {0}; int n = 0; uint64_t fence = 0;
    for (int k = 0; k < 4; k++) b[n++] = (blk){VKAT_STD, ++fence, 1, 0};   // the peak: 4 blocks, each its submission's
    for (int s = 0; s < subs; s++) {
        fence++;
        int take = -1; for (int i = 0; i < n; i++) if (b[i].live && b[i].fence < fence - 1) { take = i; break; }   // a done block, the first
        if (take < 0) { b[n] = (blk){VKAT_STD, 0, 1, 0}; take = n++; }
        b[take].fence = fence;   // the submission's block
        uint64_t idle = 0; unsigned nidle = 0;
        for (int i = 0; i < n; i++) if (b[i].live && b[i].fence < fence) {
            if (vkat_free(trim, b[i].size, b[i].fence, fence, idle, nidle)) b[i].live = 0; else { idle += b[i].size; nidle++; }
        }
    }
    int live = 0, idle = 0; for (int i = 0; i < n; i++) if (b[i].live) { live++; idle += b[i].fence < fence; }
    *idle_end = idle; return live;
}

int main(void) {
    int idle;
    CHECK(run(0, 1000, &idle) == 4 && idle == 3, "no trim: the peak's blocks stay (%d idle)", idle);
    CHECK(run(1, 1000, &idle) == 2 && idle == 1, "trim: down to the block in use and one idle (%d idle)", idle);
    CHECK(run(1, 300, &idle) == 4, "trim: not before %d idle submissions", VKAT_IDLE);
    CHECK(vkat_free(0, 32ull << 20, 10, 11, 0, 0) && vkat_free(1, 32ull << 20, 10, 11, 0, 0), "a block over 16 MiB goes at once either way");
    CHECK(vkat_free(0, VKAT_STD, 10, 11, 56ull << 20, 3), "past the 64 MiB budget at once either way");
    CHECK(!vkat_free(1, VKAT_STD, 10, 900, 0, 0), "the last idle block is kept");
    printf("arena trim: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
