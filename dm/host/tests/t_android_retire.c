// EVOLVED: 273 — DM_VK_RETIRE_DEAD_IMAGES (vka_retire.h): an image of a finalized pool is retired only when nothing else can reach it, and the switch changes what is
// freed. A model cache of images over pools: finalizing a pool frees, with the switch on, exactly its CPU-filled images that no live registration names and only the cache
// holds; GPU-written ones, pinned ones, held ones, ones with queued writes or children, recent ones and ones with a fence in flight stay. Off, nothing is freed
#include "../../gfx/vk_android/vka_retire.h"
#include <stdio.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef struct { int pool, gpu, registered, holds, rw, kids, fence; uint64_t last; uint32_t smap, refs; int freed; } img;

static int look(img *v, int n, int on, const int *pool_dead, uint64_t frame) {
    int freed = 0;
    for (int i = 0; i < n; i++) if (!v[i].freed && vkrt_retire(on, v[i].registered, pool_dead[v[i].pool], v[i].gpu, v[i].holds, v[i].rw, v[i].kids, v[i].fence,
                                                                  frame, v[i].last, v[i].smap, v[i].refs)) { v[i].freed = 1; freed++; }
    return freed;
}

int main(void) {
    CHECK(vkrt_retire(1, 0, 1, 0, 0, 0, 0, 0, 100, 10, 1, 1), "a dead, unpinned, idle CPU image only the map holds");
    CHECK(!vkrt_retire(0, 0, 1, 0, 0, 0, 0, 0, 100, 10, 1, 1), "off");
    CHECK(!vkrt_retire(1, 0, 0, 0, 0, 0, 0, 0, 100, 10, 1, 1), "a live pool");
    CHECK(!vkrt_retire(1, 1, 1, 0, 0, 0, 0, 0, 100, 10, 1, 1), "a live registration names it");
    CHECK(!vkrt_retire(1, 0, 1, 1, 0, 0, 0, 0, 100, 10, 1, 1), "GPU-written");
    CHECK(!vkrt_retire(1, 0, 1, 0, 1, 0, 0, 0, 100, 10, 1, 1), "held");
    CHECK(!vkrt_retire(1, 0, 1, 0, 0, 1, 0, 0, 100, 10, 1, 1), "region writes queued");
    CHECK(!vkrt_retire(1, 0, 1, 0, 0, 0, 1, 0, 100, 10, 1, 1), "level children");
    CHECK(!vkrt_retire(1, 0, 1, 0, 0, 0, 0, 1, 100, 10, 1, 1), "a fence in flight");
    CHECK(!vkrt_retire(1, 0, 1, 0, 0, 0, 0, 0, 100, 80, 1, 1), "used 20 frames ago");
    CHECK(!vkrt_retire(1, 0, 1, 0, 0, 0, 0, 0, 100, 10, 1, 2), "a reference beyond the map's");
    CHECK(!vkrt_retire(1, 0, 1, 0, 0, 0, 0, 0, 100, 10, 0, 0), "no map entry left");
    CHECK(vkrt_due(100, 5, 4, 0, 0) && !vkrt_due(100, 5, 5, 90, 1) && vkrt_due(120, 5, 5, 90, 1) && !vkrt_due(120, 5, 5, 90, 0), "when to look");
    // the cache: pools 0 (finalized) and 1 (live)
    img a[] = {{0, 0, 0, 0, 0, 0, 0, 10, 1, 1}, {0, 0, 0, 0, 0, 0, 0, 20, 2, 2}, {0, 1, 0, 0, 0, 0, 0, 10, 1, 1}, {0, 0, 1, 0, 0, 0, 0, 10, 1, 1},
               {0, 0, 0, 1, 0, 0, 0, 10, 1, 1}, {0, 0, 0, 0, 0, 0, 1, 10, 1, 1}, {1, 0, 0, 0, 0, 0, 0, 10, 1, 1}, {0, 0, 0, 0, 0, 0, 0, 95, 1, 1}};
    int n = (int)(sizeof a / sizeof *a), dead[2] = {1, 0};
    img b[sizeof a / sizeof *a]; for (int i = 0; i < n; i++) b[i] = a[i];
    CHECK(look(b, n, 0, dead, 100) == 0, "off: nothing freed");
    CHECK(look(a, n, 1, dead, 100) == 2 && a[0].freed && a[1].freed, "on: the two free images of the finalized pool");
    a[7].last = 60; CHECK(look(a, n, 1, dead, 100) == 1 && a[7].freed, "the recent one once 30 frames passed");
    CHECK(!a[2].freed && !a[3].freed && !a[4].freed && !a[5].freed && !a[6].freed, "GPU-written, pinned, held, fenced and live-pool images stay");
    printf("retire dead images: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
