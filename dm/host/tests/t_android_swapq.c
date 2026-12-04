// EVOLVED: 286 item 3 — the swapchain image count (dm/gfx/vk_android/vka_swapq.h): 3 on the 30 FPS presets, the 285 request on Performance 60 and with no preset,
// the env over the preset, 0 = the 285 request, and the surface's limits respected
#include "../../gfx/vk_android/vka_swapq.h"
#include <stdio.h>
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
int main(void) {
    int bad = 0, w; const char *src;
    CHECK(swq_pick(NULL, "fid30", 3, 2, 0, 8, &w, &src) == 3 && w == 3 && !strcmp(src, "preset"), "fid30");
    CHECK(swq_pick(NULL, "low30", 4, 2, 0, 8, &w, &src) == 3, "low30 with a 285 count of 4");
    CHECK(swq_pick(NULL, "perf60", 3, 2, 0, 8, &w, &src) == 3 && w == 0 && !strcmp(src, "285"), "perf60 keeps the 285 request");
    CHECK(swq_pick(NULL, NULL, 3, 3, 0, 8, &w, &src) == 3 && w == 0, "no preset");
    CHECK(swq_pick("0", "fid30", 3, 3, 0, 8, &w, &src) == 3 && w == 0 && !strcmp(src, "env"), "env 0 = 285");
    CHECK(swq_pick("4", "fid30", 3, 3, 0, 8, &w, &src) == 4, "env 4 over the preset");
    CHECK(swq_pick(NULL, "fid30", 4, 4, 0, 8, &w, &src) == 4, "under minImageCount");
    CHECK(swq_pick("9", NULL, 3, 2, 5, 8, &w, &src) == 5, "over maxImageCount");
    CHECK(swq_pick("12", NULL, 3, 2, 0, 8, &w, &src) == 8, "over the arrays");
    if (bad) { fprintf(stderr, "t_android_swapq: FAIL (%d)\n", bad); return 1; }
    printf("t_android_swapq: ok\n"); return 0;
}
