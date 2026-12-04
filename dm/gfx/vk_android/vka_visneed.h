// EVOLVED: 273 — DM_NVN_VIS_NEED (seedds/nxnative's vis_need_scan, Metal there, written again for vka_exec.c's occlusion queries): NVN's samples-passed count is read only by a
// report; a reset throws away what was counted since the last report. So after a samples-passed reset or report whose next samples-passed op is a reset, the draws up to
// it count into nothing: they begin no occlusion query (and a skipped one counts no lost sample). The reported values are the same. When the next one is a report, or the
// look-ahead does not find one (the submission's end, VKVN_GUARD ops, call nesting past 17), they count as before. Ocarina of Time puts its own reset and report around each
// queried draw (about 1,800 a frame) and every other draw in between was counted. Header-only: the decision over the kinds of the ops ahead (dm/gfx/tests/t_visneed.c)
#pragma once

enum { VKVN_OTHER = 0, VKVN_RESET = 1, VKVN_REPORT = 2, VKVN_END = 3 };   // an op ahead: a samples-passed reset, report, or the end of what can be seen
enum { VKVN_GUARD = 20000 };
typedef int (*vkvn_next_fn)(void *ctx);   // the kind of the next op ahead
static inline int vkvn_need(int on, vkvn_next_fn next, void *ctx) {
    if (!on) return 1;
    for (int g = 0; g < VKVN_GUARD; g++) {
        int k = next(ctx);
        if (k == VKVN_REPORT) return 1;
        if (k == VKVN_RESET) return 0;
        if (k == VKVN_END) return 1;
    }
    return 1;
}
