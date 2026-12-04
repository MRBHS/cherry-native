// EVOLVED: 273 — the dispatch order A/B switch (DM_VK_DISPATCH_ORDER=serial|erick|barrier), header-only so dm/gfx/tests/t_android_dorder.c runs it without a device.
// Three ways of ordering a compute dispatch against the GPU work after it, all keeping every barrier the game asked for (nvnCommandBufferBarrier, vka_exec.c OP_BARRIER):
//   serial  — a full barrier after every dispatch (the replay before "Dispatch order"; DM_NVN_DISPATCH_BARRIER=full, nxnative's diagnostic, is this mode)
//   barrier — nxnative's order (seedds/nxnative DM_NVN_DISPATCH_BARRIER=game, rewritten over this replay): consecutive dispatches with no game barrier between them overlap,
//             and one full barrier is recorded before the next work that is not a dispatch (vka_disp_settle), unless a barrier comes first. The default
//   erick   — erickmendes22/Swap2-Native@dbdc11c DM_VK_OOT_DISPATCH_OVERLAP, rewritten: the same grouping, closed by a narrower barrier whose producer is the compute stage
//             only (dispatch_write_barrier: COMPUTE_SHADER / SHADER_WRITE to ALL_COMMANDS / MEMORY_READ|WRITE), so transfer and draw work queued before the group need not drain
// Whatever the mode, a dispatch whose shared memory spills to the host buffer, an indirect dispatch under erick (Erick never grouped those) and DM_VK_NANSCAN keep the barrier
// at once. The older switches still pick a mode when DM_VK_DISPATCH_ORDER is unset: DM_VK_OOT_DISPATCH_OVERLAP=1 -> erick, DM_NVN_DISPATCH_BARRIER=full -> serial,
// DM_NVN_DISPATCH_BARRIER=game -> barrier; DM_VK_DISPATCH_ORDER=1 (272's numeric form) is serial, 0 barrier.
#pragma once
#include <stdlib.h>
#include <string.h>

enum { VKDO_BARRIER = 0, VKDO_SERIAL = 1, VKDO_ERICK = 2 };
static const char *const vkdo_names[3] = {"barrier", "serial", "erick"};

// The mode from the three switches' values (NULL = unset)
static inline int vkdo_parse(const char *order, const char *overlap, const char *nvnbar) {
    if (order && *order) {
        if (!strcmp(order, "serial") || !strcmp(order, "1") || !strcmp(order, "full")) return VKDO_SERIAL;
        if (!strcmp(order, "erick") || !strcmp(order, "2") || !strcmp(order, "overlap")) return VKDO_ERICK;
        return VKDO_BARRIER;   // "barrier", "0", "game", anything else
    }
    if (overlap && *overlap && atoi(overlap) > 0) return VKDO_ERICK;
    if (nvnbar && !strcmp(nvnbar, "full")) return VKDO_SERIAL;
    return VKDO_BARRIER;
}
static inline int vkdo_mode_env(void) { return vkdo_parse(getenv("DM_VK_DISPATCH_ORDER"), getenv("DM_VK_OOT_DISPATCH_OVERLAP"), getenv("DM_NVN_DISPATCH_BARRIER")); }

// What follows a dispatch: VKDO_NOW_FULL (a full barrier at once), VKDO_NOW_WRITE (the compute write barrier at once) or VKDO_PEND (left pending: vka_disp_pend)
enum { VKDO_PEND = 0, VKDO_NOW_FULL = 1, VKDO_NOW_WRITE = 2 };
static inline int vkdo_after_dispatch(int mode, int spill, int indirect, int nanscan) {
    if (spill || nanscan || mode == VKDO_SERIAL) return VKDO_NOW_FULL;
    if (mode == VKDO_ERICK && indirect) return VKDO_NOW_WRITE;
    return VKDO_PEND;
}
// The barrier that settles a pending group before other work: a full one (barrier), the compute write barrier (erick)
static inline int vkdo_settle_kind(int mode) { return mode == VKDO_ERICK ? VKDO_NOW_WRITE : VKDO_NOW_FULL; }
