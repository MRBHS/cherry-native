// EVOLVED: 273 — DM_NVN_ARENA_TRIM (seedds/nxnative's arena_trim, Metal there, written again for vka_dev.c's scratch blocks): the scratch kept idle blocks up to 64 MiB for the
// rest of the run, so a peak of submissions in flight (a loading screen, a burst of uploads) left them behind. With the trim an idle block that has not been taken for
// VKAT_IDLE submissions goes, down to VKAT_KEEP idle blocks, and the check runs at every submission's retire as well as at a miss; a block over the standard size or past
// the 64 MiB budget goes at once, as before. Only a block whose fence is done is ever freed. Header-only for dm/gfx/tests/t_arenatrim.c
#pragma once
#include <stdint.h>

enum { VKAT_IDLE = 600, VKAT_KEEP = 1 };
#define VKAT_STD (16ull << 20)
#define VKAT_BUDGET (64ull << 20)
// Whether an idle block goes: size, the fence of its last use (submissions), the latest fence, the idle bytes kept so far, the idle blocks kept so far
static inline int vkat_free(int trim, uint64_t size, uint64_t fence, uint64_t now, uint64_t idle_kept, unsigned idle_blocks) {
    if (size > VKAT_STD || idle_kept + size > VKAT_BUDGET) return 1;   // (as before the trim)
    return trim && idle_blocks >= VKAT_KEEP && now >= fence + VKAT_IDLE;
}
