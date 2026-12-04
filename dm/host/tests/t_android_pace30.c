// EVOLVED: 289 parts A and B — the 30 FPS pacing (dm/gfx/vk_android/vka_pacing.h).
// A: a 30 cap on 60 Hz, frames ready every 33.3 ms with random delays (some late by up to 15 ms), 600 frames: with the re-anchor no 50 -> 17 ms pair and no interval
//    under 33 ms after a late frame; the average FPS within 0.5 of the 288 path (which makes the pairs).
// B: the 288 sequence at 60 (15, 18, 15, 22, 15, 17 ms, 600 frames) takes the same decisions frame by frame through pb_gate as through 288's pb_gate_until (start,
//    asked time), 57.5 FPS and no burst; at 30 the simulated controller -> screen latency is under the 288 rule's with no slot missed in the steady state
#include "../../gfx/vk_android/vka_pacing.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
static const uint64_t R = 16666667, P30 = 33333334;
static int bad;
// A: returns FPS; counts pairs (>= 34 ms then <= 25 ms) and intervals < 33 ms after a late one
static double sim30(int reanchor, int *pairs, int *short_after_late) {
    pb_state g = {R, 1000000000ull, 0, 0}; srand(7);
    uint64_t want = 0, act = 0, asked = 0, prev = 0, piv = 0, first = 0; *pairs = 0; *short_after_late = 0; int late_prev = 0;
    for (int k = 0; k < 600; k++) {
        uint64_t ready = 1000000000ull + (uint64_t)k * P30 + (uint64_t)(rand() % 6) * 1000000ull + ((rand() % 7) == 0 ? (uint64_t)(rand() % 16) * 1000000ull : 0);
        want = pc30_want(want, ready, P30, reanchor, act, asked, &g);
        uint64_t shown = pb_grid(&g, ready > want ? ready : want); if (prev && shown < prev + R) shown = prev + R;
        int late = shown > want + R / 2;
        if (prev) { uint64_t iv = shown - prev; if (piv >= 34000000ull && iv <= 25000000ull) (*pairs)++; if (late_prev && iv < 33000000ull) (*short_after_late)++; piv = iv; }
        if (!first) first = shown;
        late_prev = late; prev = shown; act = shown; asked = want;
    }
    return 599.0 / ((prev - first) / 1e9);
}
// B at 60: the 288 rule against pb_gate, frame by frame
typedef struct { double fps; int bursts; uint64_t start[600], want[600]; double lat; int missed; } run;
static void sim(int newrule, uint64_t cap, const double *ft, int nft, uint64_t slack, run *o) {
    pb_state s = {R, 0, 0, 0}; uint64_t pres[600], shown[600]; uint64_t base = slack; int calm = 0, wmiss = 0; double cpu_end = 0, gpu_end = 0, start_prev = -1e18; uint64_t lead = 0, lead_p90 = 0, leads[600]; int nl = 0;
    memset(o, 0, sizeof *o);
    for (int k = 0; k < 600; k++) {
        double c = ft[k % nft] * 1e6, t = cpu_end;
        if (cap > R * 3 / 2 && t < start_prev + (double)cap) t = start_prev + (double)cap;
        if (k >= 4 && t < (double)shown[k - 3]) t = (double)shown[k - 3];
        uint64_t hold = cap > R * 3 / 2 ? cap : R;
        uint64_t u = newrule ? pb_gate((uint64_t)t, k ? shown[k - 1] : 0, hold, lead, lead_p90, R, slack) : pb_gate_until((uint64_t)t, k ? shown[k - 1] : 0, hold, lead, R);
        if (u > t) t = (double)u;
        start_prev = t; o->start[k] = (uint64_t)t;
        cpu_end = t + c; double gs = cpu_end > gpu_end ? cpu_end : gpu_end; gpu_end = gs + c; pres[k] = (uint64_t)gpu_end;
        lead = pb_lead(lead, (uint64_t)t, pres[k]); leads[nl++] = pres[k] - (uint64_t)t;
        if (nl % 150 == 0) { uint64_t a[150]; memcpy(a, leads + nl - 150, sizeof a); for (int i = 1; i < 150; i++) { uint64_t x = a[i]; int j = i - 1; while (j >= 0 && a[j] > x) { a[j + 1] = a[j]; j--; } a[j + 1] = x; } lead_p90 = a[134]; }
        uint64_t w = hold == R ? pb_want(&s, pres[k]) : pres[k]; o->want[k] = w;
        uint64_t sh = pb_shown(&s, w);
        if (hold > R && k && sh < shown[k - 1] + hold - R / 2) { sh = pb_grid(&s, shown[k - 1] + hold - R / 2); s.last_shown = sh; }
        if (hold > R && k && sh > shown[k - 1] + hold + R / 2) { wmiss++; if (k > 400) o->missed++; }
        if (newrule && hold > R && k % 30 == 29) { slack = pb_slack_step(slack, base, R, wmiss > 0, &calm); wmiss = 0; }   // (the window: the slack adapts)
        shown[k] = sh; o->lat += (double)sh - t;
        if (k >= 2) { double a = (double)shown[k - 1] - (double)shown[k - 2], b = (double)sh - (double)shown[k - 1]; if (a >= 33e6 && b <= 8e6) o->bursts++; }
    }
    o->fps = 599 / (((double)shown[599] - (double)shown[0]) / 1e9); o->lat = o->lat / 600 / 1e6;
}
int main(void) {
    int p0, s0, p1, s1; double f288 = sim30(0, &p0, &s0), f289 = sim30(1, &p1, &s1);
    printf("A: 288 %.2f FPS, %d pairs, %d short after late; 289 %.2f FPS, %d pairs, %d short after late\n", f288, p0, s0, f289, p1, s1);
    CHECK(p1 == 0, "%d pairs 50/17 with the re-anchor", p1);
    CHECK(s1 == 0, "%d intervals under 33 ms after a late frame", s1);
    CHECK(f288 - f289 <= 0.5, "FPS fell %.2f against the 288 path", f288 - f289);
    const double a60[] = {15, 18, 15, 22, 15, 17};
    static run o288, o289; sim(0, R, a60, 6, 4000000, &o288); sim(1, R, a60, 6, 4000000, &o289);
    CHECK(!memcmp(o288.start, o289.start, sizeof o288.start) && !memcmp(o288.want, o289.want, sizeof o288.want), "the 60 decisions changed");
    CHECK(o289.fps == o288.fps && o289.bursts == 0 && o288.bursts == 0, "60: %.2f FPS against 288 %.2f, %d bursts", o289.fps, o288.fps, o289.bursts);
    const double a30[] = {25, 28, 30, 26, 31, 27, 29, 32, 25, 30};   // (frames that fit the 33.3 ms period: a slot is missable only by the rule)
    static run q288, q289; sim(0, 2 * R, a30, 10, 4000000, &q288); sim(1, 2 * R, a30, 10, 4000000, &q289);
    printf("B: 60 %.2f FPS %d bursts (same as 288); 30 latency 288 %.1f ms, 289 %.1f ms, slots missed in the steady state %d (288 %d)\n", o289.fps, o289.bursts, q288.lat, q289.lat, q289.missed, q288.missed);
    CHECK(q289.lat < q288.lat, "30: latency %.1f not under 288's %.1f", q289.lat, q288.lat);
    CHECK(q289.missed == 0, "30: %d slots missed", q289.missed);
    int calm = 0; uint64_t sl = pb_slack_step(4000000, 4000000, R, 1, &calm); CHECK(sl == 6000000, "slack after a miss");
    sl = pb_slack_step(sl, 4000000, R, 0, &calm); sl = pb_slack_step(sl, 4000000, R, 0, &calm); CHECK(sl == 4000000, "slack after 2 calm windows (290: 1 ms each) %llu", (unsigned long long)sl);
    if (bad) { fprintf(stderr, "t_android_pace30: FAIL (%d)\n", bad); return 1; }
    printf("t_android_pace30: ok\n"); return 0;
}
