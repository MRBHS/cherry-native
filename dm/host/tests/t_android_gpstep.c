// EVOLVED: 286 item 8 — the GPU profile's step classification (dm/gfx/vk_android/vka_gpstep.h): a synthetic frame of N passes and M barriers is reported with N passes,
// the dispatches and copies between them as such, and the barriers with nothing recorded as bare steps. The 285 layout (a timestamp before each barrier, its time
// carried to the step after it) is replayed beside it to show it lost the passes
#include "../../gfx/vk_android/vka_gpstep.h"
#include <stdio.h>

#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
static gps_mark m[4096]; static int n;
static uint64_t P, O, D;
static void put(int kind, uint32_t nc) { m[n++] = (gps_mark){kind, P, O, D, nc}; }
// a frame: submission start, then for each pass: its draws and the pass, a barrier mark; every third pass a dispatch and a barrier; extra bare barriers; a copy
static void frame(int npass, int extra, int pre) {
    n = 0; P = O = D = 0; put(1, 0);
    for (int i = 0; i < npass; i++) {
        D += 100; P++; if (pre) put(4, 0); put(0, 0);
        if (i % 3 == 0) { if (pre) put(4, 1); put(0, 1); }
        if (i == 5) { put(2, 0); }   // a part start
    }
    for (int j = 0; j < extra; j++) { if (pre) put(4, 0); put(0, 0); }
    O++; if (pre) put(4, 0); put(0, 0);
}
static void count(int pre285, int *np, int *nd, int *nx, int *nb) {
    *np = *nd = *nx = *nb = 0;
    for (int i = 1; i < n; i++) {
        if (pre285 && m[i].kind == 4) continue;   // 285: the pre-barrier mark's own step went to the next one, typed against the pre mark
        int t = gps_type(&m[i - 1], &m[i]);
        if (t == GPS_PASS) (*np)++; else if (t == GPS_DISP) (*nd)++; else if (t == GPS_XFER) (*nx)++; else if (t == GPS_BARE) (*nb)++;
    }
}
int main(void) {
    int bad = 0, np, nd, nx, nb;
    int Ns[] = {1, 3, 66, 700}, Ms[] = {0, 4, 31};
    for (unsigned a = 0; a < 4; a++) for (unsigned b = 0; b < 3; b++) {
        int N = Ns[a], M = Ms[b];
        frame(N, M, 0); count(0, &np, &nd, &nx, &nb);
        CHECK(np == N, "N=%d M=%d: %d passes reported", N, M, np);
        CHECK(nd == (N + 2) / 3, "N=%d M=%d: %d dispatch steps, want %d", N, M, nd, (N + 2) / 3);
        CHECK(nx == 1, "N=%d M=%d: %d copy steps", N, M, nx);
        CHECK(nb == M, "N=%d M=%d: %d bare barriers, want %d", N, M, nb, M);
        frame(N, M, 1); int p285, d2, x2, b2; count(1, &p285, &d2, &x2, &b2);
        CHECK(p285 == 0, "N=%d M=%d: the 285 layout kept %d passes (expected to lose them)", N, M, p285);
        printf("N=%d M=%d: passes %d, dispatches %d, copies %d, bare %d (285 layout: passes %d)\n", N, M, np, nd, nx, nb, p285);
    }
    if (bad) { fprintf(stderr, "t_android_gpstep: FAIL (%d)\n", bad); return 1; }
    printf("t_android_gpstep: ok\n"); return 0;
}
