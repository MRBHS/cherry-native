// EVOLVED: 273 — DM_VK_OOT_CS_RETILE (erickmendes22/Swap2-Native@dbdc11c): when Ocarina's hot 9e6b compute is launched as 8x4x2 with Z doubled. Header-only for
// dm/host/tests/t_android_csretile.c, which also runs the SPIR-V rewriters (vka_spvpatch.c) on a synthetic module and checks the invocations stay the same
#pragma once
#include <stdint.h>

#define VKRT_OOT_CS_KEY UINT64_C(0x9e6b00b050e30801)
// on: the switch; oot: the running game is Ocarina of Time; a direct grid of positive counts whose doubled Z fits the device's limit
static inline int vkrt_cs_retile(int on, int oot, uint64_t key, int indirect, int spill, int x, int y, int z, uint32_t max_z) {
    return on && oot && key == VKRT_OOT_CS_KEY && !indirect && !spill && x > 0 && y > 0 && z > 0 && (uint32_t)z <= max_z / 2u;
}
// The global invocation an 8x4x2 launch of (x, y, 2z) groups gives for group (gx, gy, gz) and local (lx, ly, lz), and the original 8x4x4 group and local it stands for
static inline void vkrt_map(uint32_t gx, uint32_t gy, uint32_t gz, uint32_t lx, uint32_t ly, uint32_t lz, uint32_t glob[3], uint32_t grp[3], uint32_t loc[3]) {
    glob[0] = gx * 8 + lx; glob[1] = gy * 4 + ly; glob[2] = gz * 2 + lz;
    grp[0] = gx; grp[1] = gy; grp[2] = gz >> 1;
    loc[0] = lx; loc[1] = ly; loc[2] = (gz & 1) * 2 + lz;
}
