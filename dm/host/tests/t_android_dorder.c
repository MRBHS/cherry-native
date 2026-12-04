// EVOLVED: 273 — DM_VK_DISPATCH_ORDER=serial|erick|barrier (vka_dorder.h): the switches pick the modes, each mode records different barriers (no empty switch), and the
// independence test: over random command streams (dispatches, the game's barriers, draws, copies, spills, indirect dispatches, NaN scans) no mode lets work that is not a
// dispatch run while a dispatch's writes are unordered, the game's barriers order everything, and only serial orders a dispatch against the next one with no game barrier.
// The replay's rule is modelled as vka_draw.c records it: pending until vka_disp_settle before other work, cleared by any full barrier.
#include "../../gfx/vk_android/vka_dorder.h"
#include <stdio.h>
#include <stdlib.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { OP_DISP, OP_GAME_BAR, OP_DRAW, OP_COPY };
typedef struct { int full, write, pend_dropped, unordered_other, max_overlap; } run_t;

// Replays one stream: unordered = dispatches whose writes no barrier has ordered yet
static run_t replay(int mode, const int *op, const int *flags, int n) {
    run_t r = {0}; int pend = 0, unordered = 0;
    for (int i = 0; i < n; i++) {
        if (op[i] == OP_DISP) {
            int spill = flags[i] & 1, ind = flags[i] & 2, nan = flags[i] & 4;
            unordered++; if (unordered > r.max_overlap) r.max_overlap = unordered;
            int a = vkdo_after_dispatch(mode, spill, ind, nan);
            if (a == VKDO_NOW_FULL) { r.full++; pend = 0; unordered = 0; }
            else if (a == VKDO_NOW_WRITE) { r.write++; pend = 0; unordered = 0; }
            else { if (pend) r.pend_dropped++; pend = 1; }
        } else if (op[i] == OP_GAME_BAR) { r.full++; pend = 0; unordered = 0; }   // vka_barrier_at clears vka_disp_pend
        else {   // a draw or copy: vka_disp_settle first
            if (pend) { if (vkdo_settle_kind(mode) == VKDO_NOW_WRITE) r.write++; else r.full++; pend = 0; unordered = 0; }
            if (unordered) r.unordered_other++;
        }
    }
    return r;
}

int main(void) {
    // the switches
    CHECK(vkdo_parse(NULL, NULL, NULL) == VKDO_BARRIER, "default barrier");
    CHECK(vkdo_parse("serial", NULL, NULL) == VKDO_SERIAL && vkdo_parse("1", NULL, NULL) == VKDO_SERIAL, "serial and 272's 1");
    CHECK(vkdo_parse("erick", NULL, NULL) == VKDO_ERICK, "erick");
    CHECK(vkdo_parse("barrier", "1", "full") == VKDO_BARRIER, "DM_VK_DISPATCH_ORDER wins");
    CHECK(vkdo_parse(NULL, "1", NULL) == VKDO_ERICK, "DM_VK_OOT_DISPATCH_OVERLAP=1 -> erick");
    CHECK(vkdo_parse(NULL, "0", "full") == VKDO_SERIAL, "DM_NVN_DISPATCH_BARRIER=full -> serial");
    CHECK(vkdo_parse(NULL, NULL, "game") == VKDO_BARRIER, "DM_NVN_DISPATCH_BARRIER=game -> barrier");
    // each mode records something different on the same stream (no empty switch)
    int op[8] = {OP_DISP, OP_DISP, OP_DISP, OP_DRAW, OP_DISP, OP_GAME_BAR, OP_DISP, OP_COPY}, fl[8] = {0};
    run_t s = replay(VKDO_SERIAL, op, fl, 8), b = replay(VKDO_BARRIER, op, fl, 8), e = replay(VKDO_ERICK, op, fl, 8);
    CHECK(s.full == 6 && s.write == 0, "serial: a full barrier after each of 5 dispatches + the game's (%d/%d)", s.full, s.write);
    CHECK(b.full == 3 && b.write == 0, "barrier: settle before the draw, the game's, settle before the copy (%d/%d)", b.full, b.write);
    CHECK(e.full == 1 && e.write == 2, "erick: compute write barriers at the two settles, the game's full (%d/%d)", e.full, e.write);
    CHECK(s.max_overlap == 1 && b.max_overlap == 3 && e.max_overlap == 3, "overlap: serial 1, barrier/erick 3 (%d %d %d)", s.max_overlap, b.max_overlap, e.max_overlap);
    // the independence test over random streams
    srand(273); int streams = 20000, bad[3] = {0}, overl[3] = {0};
    for (int t = 0; t < streams; t++) {
        int n = 4 + rand() % 60, o[64], f[64];
        for (int i = 0; i < n; i++) { int r = rand() % 10; o[i] = r < 6 ? OP_DISP : r < 7 ? OP_GAME_BAR : r < 9 ? OP_DRAW : OP_COPY; f[i] = rand() % 16 == 0 ? 1 << (rand() % 3) : 0; }
        for (int m = 0; m < 3; m++) {
            run_t r = replay(m, o, f, n);
            if (r.unordered_other) bad[m]++;
            if (r.max_overlap > 1) overl[m]++;
            if (m == VKDO_SERIAL && r.max_overlap > 1) bad[m]++;
        }
    }
    for (int m = 0; m < 3; m++) CHECK(!bad[m], "%s: %d of %d streams let other work see unordered dispatch writes", vkdo_names[m], bad[m], streams);
    CHECK(!overl[VKDO_SERIAL] && overl[VKDO_BARRIER] > streams / 2 && overl[VKDO_ERICK] > streams / 2, "dispatches overlap under barrier/erick only");
    printf("dispatch order: %d checks, %d failed (independence over %d streams: barrier %s; the default stays barrier)\n", checks, fails, streams, bad[VKDO_BARRIER] ? "FAILED" : "passed");
    return fails != 0;
}
