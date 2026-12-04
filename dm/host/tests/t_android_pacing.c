// EVOLVED: 288 part B — the pacing (dm/gfx/vk_android/vka_pacing.h) on a simulation of the whole path: the game's CPU work, the GPU after it (the two overlap across
// frames), the present when the GPU is done, a FIFO swapchain of 4 images on a 60 Hz panel (an image shown at a vsync, at most one a vsync), vkAcquireNextImageKHR
// blocking while every image waits to be shown or is shown, and the game's own frame-rate cap. 287 had no such test.
// 60 cap, frames of 15, 18, 15, 22, 15, 17 ms (CPU and GPU each) for 600 frames: over 52 FPS, at most 1 ready frame waiting, none pushed more than one vsync, no burst.
// 30 cap, frames of 25-35 ms: input -> screen lower than the 286 path. B3 fires at under 90 % of the cap with a full queue. Off: the 286 path
#include "../../gfx/vk_android/vka_pacing.h"
#include <stdio.h>
#include <string.h>
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
enum { N = 600 };
static const double R = 1e9 / 60.0;
typedef struct { double fps, lat, maxready, maxpush; int bursts; } res;
static uint64_t pres[N], shown[N];
static res sim(int pacing, double cap_period, const double *ft, int nft) {
    pb_state s = {(uint64_t)R, 0, 0, 0}; memset(pres, 0, sizeof pres); memset(shown, 0, sizeof shown);
    double cpu_end = 0, gpu_end = 0, start_prev = -1e18, lat = 0; uint64_t lead = 0, maxready = 0, maxpush = 0; int bursts = 0;
    for (int k = 0; k < N; k++) {
        double c = ft[k % nft] * 1e6, g = c;
        double t = cpu_end;                                                           // the game is free to start
        if (cap_period > 0 && t < start_prev + cap_period) t = start_prev + cap_period;   // its own frame-rate cap
        if (k >= 4 && t < (double)shown[k - 3]) t = (double)shown[k - 3];             // vkAcquireNextImageKHR: 4 images, the oldest is free once the next is on screen
        if (pacing) { uint64_t hold = cap_period > 1.5 * R ? (uint64_t)cap_period : (uint64_t)R; uint64_t u = pb_gate_until((uint64_t)t, k ? shown[k - 1] : 0, hold, lead, (uint64_t)R); if (u > t) t = (double)u; }   // B1
        int ready = 0; for (int j = 0; j < k; j++) if (pres[j] <= (uint64_t)t && shown[j] > (uint64_t)t) ready++;
        if (ready > maxready) maxready = ready;
        start_prev = t;
        cpu_end = t + c; double gs = cpu_end > gpu_end ? cpu_end : gpu_end; gpu_end = gs + g;
        pres[k] = (uint64_t)gpu_end; lead = pb_lead(lead, (uint64_t)t, pres[k]);
        uint64_t sh;
        if (pacing) { uint64_t w = pb_want(&s, pres[k]); sh = pb_shown(&s, w); }    // B2: asked at max(now, last + refresh)
        else sh = pb_shown(&s, pres[k]);
        if (cap_period > 1.5 * R && k && sh < shown[k - 1] + (uint64_t)cap_period - (uint64_t)(R / 2)) sh = pb_grid(&s, shown[k - 1] + (uint64_t)cap_period - (uint64_t)(R / 2)), s.last_shown = sh;   // (a 30 cap holds two refreshes)
        shown[k] = sh;
        double push = (double)sh - (double)pb_grid(&s, pres[k]); if (push > maxpush) maxpush = push;
        lat += (double)sh - t;   // input read at the frame's start
        if (k >= 2) { double a = (double)shown[k - 1] - (double)shown[k - 2], b = (double)sh - (double)shown[k - 1]; if (a >= 33e6 && b <= 8e6) bursts++; }
    }
    res r = {(N - 1) / (((double)shown[N - 1] - (double)shown[0]) / 1e9), lat / N / 1e6, maxready, maxpush / 1e6, bursts};
    return r;
}
int main(void) {
    int bad = 0;
    const double a60[] = {15, 18, 15, 22, 15, 17};
    res on = sim(1, 0, a60, 6), off = sim(0, 0, a60, 6);
    printf("60 cap: pacing %.1f FPS, latency %.1f ms, max ready %.0f, max push %.2f ms, bursts %d; 286 path %.1f FPS, latency %.1f ms, max ready %.0f\n",
           on.fps, on.lat, on.maxready, on.maxpush, on.bursts, off.fps, off.lat, off.maxready);
    CHECK(on.fps > 52, "60 cap: %.1f FPS (want over 52)", on.fps);
    CHECK(on.maxready <= 1, "60 cap: %.0f frames ready at once", on.maxready);
    CHECK(on.maxpush <= R / 1e6 + 0.01, "60 cap: a frame pushed %.2f ms (over one vsync)", on.maxpush);
    CHECK(on.bursts == 0, "60 cap: %d bursts", on.bursts);
    const double a30[] = {25, 30, 35, 28, 33, 26, 31, 35, 25, 29};
    res on30 = sim(1, 2 * R, a30, 10), off30 = sim(0, 2 * R, a30, 10);
    printf("30 cap: pacing latency %.1f ms (%.1f FPS), 286 path %.1f ms (%.1f FPS)\n", on30.lat, on30.fps, off30.lat, off30.fps);
    CHECK(on30.lat < off30.lat, "30 cap: latency %.1f ms not under the 286 path's %.1f", on30.lat, off30.lat);
    CHECK(pb_guard(50, 60, 1.6) && !pb_guard(55, 60, 1.6) && !pb_guard(50, 60, 0.8) && !pb_guard(50, 0, 2), "B3");
    pb_state z = {0}; CHECK(pb_want(&z, 123) == 123, "off: no time asked changes");
    if (bad) { fprintf(stderr, "t_android_pacing: FAIL (%d)\n", bad); return 1; }
    printf("t_android_pacing: ok\n"); return 0;
}
