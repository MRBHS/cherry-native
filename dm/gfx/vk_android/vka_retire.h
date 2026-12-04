// EVOLVED: 273 — DM_VK_RETIRE_DEAD_IMAGES (the idea of erickmendes22/Swap2-Native@dbdc11c, rewritten for this texture cache): which images of finalized texture pools may
// be let go, header-only so dm/host/tests/t_android_retire.c runs it. An image whose pool the game finalized (nvn_pool_live no longer its generation: img_pool_dead) can no
// longer be named by a descriptor of that pool (write_tex gives its slots the null view), so its memory is waste once nothing else can reach it. It is retired only when
// all of these hold, else it waits for the next check (a pending one is retried every 30 frames):
//   - no live registration names it (another pool's slot, an alias of the storage) and every reference it has is a serial-map entry (smap_n == refs: no pass, view or
//     copy holds it by pointer), no holds, no queued region writes, no level children;
//   - it was not written by the GPU (its content is not in guest memory; such an image is left to the pressure eviction, which logs it);
//   - it was not used for VKRT_KEEP frames and its last fence is done.
#pragma once
#include <stdint.h>

enum { VKRT_KEEP = 30 };
static inline int vkrt_retire(int on, int registered, int pool_dead, int gpu_owned, int holds, int rw_pend, int nkids, int fence_pending,
                              uint64_t frame, uint64_t last_frame, uint32_t smap_n, uint32_t refs) {
    if (!on || registered || !pool_dead || gpu_owned || holds || rw_pend || nkids || fence_pending) return 0;
    if (!last_frame || frame <= last_frame || frame - last_frame < VKRT_KEEP) return 0;
    return smap_n && smap_n == refs;
}
// When to look: a pool was finalized since the last look, or a candidate was refused and 30 frames passed
static inline int vkrt_due(uint64_t frame, uint64_t fin, uint64_t seen_fin, uint64_t checked, int retry) {
    return frame && (fin != seen_fin || (retry && frame >= checked + 30));
}
