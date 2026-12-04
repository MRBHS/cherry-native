// EVOLVED: 288 part F — DM_DIAG_LEVEL (dm/gfx/vk_android/vka_diag.h): a synthetic frame of 1,500 draws, 3,000 queries, 10 submissions and 50 faults through counters
// gated as the replay's sites are (VKA_DIAG) increments none at level 0 and prints no "[m]" line but latency and frames; level 1 counts them all and prints every line
// (as 287); the pacing and ADPF decisions for the same frames are the same at both levels (they never read a diagnostic counter)
#include "../../gfx/vk_android/vka_diag.h"
#include "../../gfx/vk_android/vka_pacing.h"
#include "../../gfx/vk_android/vka_tadpf.h"
#include <stdio.h>
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
int vka_diag_level;
static unsigned long long c_draw, c_query, c_sub, c_fault, c_m10, c_sync;
static void draw(void) { if (VKA_DIAG) c_draw++; }          // (the barrier-site, view-memo and c0 histogram counters)
static void query(void) { if (VKA_DIAG) c_query++; }        // (oqa_report, the value histogram)
static void submit(void) { if (VKA_DIAG) { c_sub++; c_m10++; } }   // (the submitters count, the clock sample)
static void fault(void) { if (VKA_DIAG) c_fault++; }        // (the write-fault handler's time and threads)
static void fence(void) { if (VKA_DIAG) c_sync++; }          // (the fencesync origin)
static const char *const lines[] = {"latency", "frames", "fstep", "vsync", "present", "presentq", "barriers", "memubarrier", "barriertime", "poolneed", "uploadlead", "pool", "upload",
                                    "occlusion", "segjoin", "wpfault", "adpfrefuse", "clock", "fs", "submitters", "maps", "memory", "gpuclock", "fencesync"};
static void decide(uint64_t *gates, int64_t *adpf) {   // the decisions over 60 frames
    pb_state s = {16666667, 1, 0, 0}; uint64_t lead = 0, seq = 0;
    for (int k = 0; k < 60; k++) { uint64_t t = 1000000000ull + (uint64_t)k * 16666667ull, sh = pb_shown(&s, t + 30000000); gates[k] = pb_gate_until(t, sh, 16666667, lead, 16666667); lead = pb_lead(lead, t, t + 30000000);
        int src; adpf[k] = tadpf_pick(12000000ull + (uint64_t)k * 1000, (uint64_t)k + 1, &seq, 15.7, 16666667, &src); }
}
int main(void) {
    int bad = 0;
    for (int lv = 0; lv < 2; lv++) {
        vka_diag_level = lv; c_draw = c_query = c_sub = c_fault = c_m10 = c_sync = 0;
        for (int i = 0; i < 1500; i++) draw();
        for (int i = 0; i < 3000; i++) query();
        for (int i = 0; i < 10; i++) { submit(); fence(); }
        for (int i = 0; i < 50; i++) fault();
        int nl = 0; for (unsigned i = 0; i < sizeof lines / sizeof lines[0]; i++) nl += diag_line_on(lv, lines[i]);
        if (!lv) { CHECK(!c_draw && !c_query && !c_sub && !c_fault && !c_m10 && !c_sync, "level 0 counted"); CHECK(nl == 2, "level 0 prints %d [m] lines (want latency and frames)", nl); }
        else { CHECK(c_draw == 1500 && c_query == 3000 && c_sub == 10 && c_fault == 50 && c_sync == 10, "level 1 did not count"); CHECK(nl == (int)(sizeof lines / sizeof lines[0]), "level 1 lines %d", nl); }
    }
    uint64_t g0[60], g1[60]; int64_t a0[60], a1[60];
    vka_diag_level = 0; decide(g0, a0); vka_diag_level = 1; decide(g1, a1);
    CHECK(!memcmp(g0, g1, sizeof g0) && !memcmp(a0, a1, sizeof a0), "the decisions differ between levels");
    CHECK(diag_spike_max(0, 0) == 0 && diag_spike_max(0, 1) == 3 && diag_spike_max(1, 0) == 3 && diag_spike_max(2, 0) > 1000, "spike capture limits");
    if (bad) { fprintf(stderr, "t_android_diag: FAIL (%d)\n", bad); return 1; }
    printf("t_android_diag: ok\n"); return 0;
}
