// EVOLVED: 285 item 1 — the per-thread ADPF report (dm/gfx/vk_android/vka_tadpf.h): N presents give N reports, none of them 0, with and without a frame's recording time
// (284 sent nothing when the worker never published one: "(0 reports)" in every window)
#include "../../gfx/vk_android/vka_tadpf.h"
#include <stdio.h>
#include <string.h>

#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)

static int run(int n, int with_frame, double window_ms, int64_t target, int *by) {
    uint64_t seq0 = 0; int reps = 0, zero = 0;
    for (int i = 0; i < n; i++) {
        uint64_t fr = with_frame ? 12000000ull + (uint64_t)i * 1000 : 0, sq = with_frame ? (uint64_t)(i / 2 + 1) : 0;   // (a new frame every second present)
        int src = -1; int64_t v = tadpf_pick(fr, sq, &seq0, window_ms, target, &src);
        reps++; if (v <= 0) zero++; if (src >= 0 && src < TADPF_SRC_N) by[src]++;
    }
    return zero ? -zero : reps;
}

int main(void) {
    int bad = 0, by[TADPF_SRC_N];
    struct { int fr; double win; int64_t tg; const char *what; } c[] = {
        {1, 15.7, 16666667, "frame times"}, {0, 15.7, 16666667, "no frame time: the window's"}, {0, 0, 16666667, "neither: the target"}, {0, 0, 0, "nothing at all"}, {1, 0, 0, "frame times only"} };
    for (unsigned k = 0; k < sizeof c / sizeof c[0]; k++) {
        for (int i = 0; i < TADPF_SRC_N; i++) by[i] = 0;
        int r = run(600, c[k].fr, c[k].win, c[k].tg, by);
        CHECK(r == 600, "%s: %d reports of 600 (negative: that many were 0)", c[k].what, r);
        CHECK(by[0] + by[1] + by[2] == 600, "%s: every report has a source", c[k].what);
        if (c[k].fr) CHECK(by[TADPF_SRC_FRAME] == 300, "%s: %d frame reports of 300 new frames", c[k].what, by[TADPF_SRC_FRAME]);
        else CHECK(by[TADPF_SRC_FRAME] == 0, "%s: no frame report without frames", c[k].what);
        printf("%s: frame %d window %d target %d\n", c[k].what, by[0], by[1], by[2]);
    }
    {   // 289 part C: Fidelity's period reports and its clock guard
        uint64_t prev = 0; const int64_t P = 33333333;
        CHECK(tadpf_period(&prev, 1000000000ull, P) == 0, "no report without a previous start");
        CHECK(tadpf_period(&prev, 1000000000ull + 35000000ull, P) == 35000000, "the whole frame start to start");
        CHECK(tadpf_period(&prev, 1035000000ull + 200000000ull, P) == 0, "a pause over 4 periods falls back");
        int low = 0;
        CHECK(!tadpf_fid_guard(&low, 2400, 8, 9), "one low gameplay window keeps it");
        CHECK(!tadpf_fid_guard(&low, 2400, 2, 9) && low == 1, "a loading window neither counts nor resets");
        CHECK(tadpf_fid_guard(&low, 2400, 8, 9), "two low gameplay windows in a row turn it off");
        low = 0; tadpf_fid_guard(&low, 2400, 8, 9); tadpf_fid_guard(&low, 3200, 8, 9);
        CHECK(!tadpf_fid_guard(&low, 2400, 8, 9), "a fast window between resets the count");
        CHECK(!strcmp(tadpf_src_name[TADPF_SRC_PERIOD], "period"), "the source's name");
        printf("289 C: period reports and the Fidelity guard ok\n");
    }
    if (bad) { fprintf(stderr, "t_android_tadpf: FAIL (%d)\n", bad); return 1; }
    printf("t_android_tadpf: ok\n"); return 0;
}
