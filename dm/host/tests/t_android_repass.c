// EVOLVED: 286 item 9a — the repeat finder (dm/gfx/vk_android/vka_repass.h): a depth prepass and its colour pass over the same 1,450 draws are found as a repeat by the
// game (other op records), not identical (another pixel program); the same op records replayed in one submission are the replay's; small passes and different draw
// sets are not repeats
#include "../../gfx/vk_android/vka_repass.h"
#include <stdio.h>
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
static rpx_pass pass_of(int n, uint64_t vs, uint64_t fs, uint64_t src0, uint32_t sub) {
    rpx_pass p = {0}; p.sub = sub;
    for (int i = 0; i < n; i++) { p.geo = rpx_mix(p.geo, vs + (uint64_t)i * 7); p.full = rpx_mix(rpx_mix(p.full, vs + (uint64_t)i * 7), fs); p.src = rpx_mix(p.src, src0 + (uint64_t)i * 32); p.draws++; }
    return p;
}
int main(void) {
    int bad = 0, a, b;
    rpx_pass P[6];
    P[0] = pass_of(30, 1, 2, 0x1000, 1);        // a shadow pass
    P[1] = pass_of(1450, 10, 0, 0x8000, 1);     // depth prepass (no pixel program)
    P[2] = pass_of(1450, 10, 99, 0x20000, 1);   // colour pass: same geometry, its own op records
    P[3] = pass_of(40, 1, 2, 0x1000, 1);
    CHECK(rpx_find(P, 4, &a, &b) && a == 1 && b == 2, "prepass/colour not found (%d,%d)", a, b);
    CHECK(P[1].full != P[2].full, "different pixel programs read as identical");
    CHECK(rpx_origin(&P[a], &P[b]) == 0, "the game's two passes read as the replay's");
    P[4] = pass_of(1450, 10, 99, 0x20000, 1);   // the colour pass's op records again in the same submission
    { rpx_pass T[2] = {P[2], P[4]}; CHECK(rpx_find(T, 2, &a, &b) && rpx_origin(&T[a], &T[b]) == 1 && T[a].full == T[b].full, "a replayed pass not found as the same records"); }
    P[5] = pass_of(1450, 10, 99, 0x20000, 2);   // the same command memory submitted again
    CHECK(rpx_origin(&P[2], &P[5]) == 2 && rpx_origin(&P[2], &P[4]) == 1, "re-submission vs replay");
    rpx_pass Q[2] = {pass_of(30, 1, 2, 0x1000, 1), pass_of(30, 1, 2, 0x1000, 1)};
    CHECK(!rpx_find(Q, 2, &a, &b), "a small repeat reported");
    rpx_pass R[2] = {pass_of(1450, 10, 0, 0x8000, 1), pass_of(1450, 11, 0, 0x8000, 1)};
    CHECK(!rpx_find(R, 2, &a, &b), "different draw sets reported");
    if (bad) { fprintf(stderr, "t_android_repass: FAIL (%d)\n", bad); return 1; }
    printf("t_android_repass: ok\n"); return 0;
}
