// EVOLVED: 273 — §7.2 "other records": inline uniform updates (OP_UPDATE_UB) outside a render pass each recorded a copy and a full barrier, so a run of them (an engine
// refreshing many constant buffers between passes) paid one ALL_COMMANDS barrier each, on the CPU (the driver's recording) and on the GPU (a drain each). DM_VK_UB_BATCH
// (default 1): when the record right after an update is another update whose destination range overlaps none of the run's, the barrier is left for the run's last one;
// transfer writes to disjoint ranges need no order among themselves, and the run's last barrier orders all of them before whatever follows. An overlap, any other record,
// or the end of the list records it at once, as before. Header-only for dm/gfx/tests/t_ubbatch.c
#pragma once
#include <stdint.h>

enum { VKUB_RUN = 64 };   // ranges a run remembers; past it the barrier is recorded
typedef struct { uint64_t lo[VKUB_RUN], hi[VKUB_RUN]; int n; } vkub_run;
// After an update of [dst, dst + n): whether its barrier can wait for the next update, whose range is [ndst, ndst + nn) (next_is_ub 0: anything else)
static inline int vkub_defer(int on, vkub_run *r, uint64_t dst, uint64_t n, int next_is_ub, uint64_t ndst, uint64_t nn) {
    if (r->n < VKUB_RUN) { r->lo[r->n] = dst; r->hi[r->n] = dst + n; r->n++; }
    if (!on || !next_is_ub || r->n >= VKUB_RUN) { r->n = 0; return 0; }
    for (int i = 0; i < r->n; i++) if (ndst < r->hi[i] && r->lo[i] < ndst + nn) { r->n = 0; return 0; }
    return 1;
}
