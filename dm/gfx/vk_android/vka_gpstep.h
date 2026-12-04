// EVOLVED: 286 item 8 — the GPU profile's step classification (vka_gprof.c report), shared with the host test t_android_gpstep. Each timestamp mark carries the
// replay's counters when it was written; a step is the time from one mark to the next and is typed by what the counters show it recorded: a pass (the pass counter
// grew), a dispatch (it recorded compute), a clear / copy (ops or draws grew), else nothing recorded (a bare barrier, an upload, a writeback). A submission or part
// start (kinds 1 and 2) is the gap before it, not a step. This is 284's rule unchanged: 285 put a timestamp before each barrier (kind 4) and gave the time between it
// and the work before to the next step, so the pass counter's growth was seen by the pre-barrier mark and lost (the "3 passes" frames); 286 removes those marks.
#pragma once
#include <stdint.h>
enum { GPS_SKIP, GPS_PASS, GPS_DISP, GPS_XFER, GPS_BARE };
typedef struct { int kind; uint64_t passes, ops, draws; uint32_t nc; } gps_mark;
static inline int gps_type(const gps_mark *prev, const gps_mark *cur) {
    if (cur->kind == 1 || cur->kind == 2) return GPS_SKIP;
    if (cur->passes > prev->passes) return GPS_PASS;
    if (cur->nc) return GPS_DISP;
    if (cur->ops > prev->ops || cur->draws > prev->draws) return GPS_XFER;
    return GPS_BARE;
}
