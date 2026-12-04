// EVOLVED: 273 — DM_VK_OOT_GSR2: erickmendes22/Swap2-Native@dbdc11c, taken whole (the shaders: gsr2/, Qualcomm Innovation Center, BSD-3-Clause, gsr2/LICENSE)
// Opt-in Qualcomm GSR2 temporal reconstruction of Ocarina's actual scene.
// Source: current NDSR sqrt-encoded colour; motion: optical from previous scene.
// No guest shader ABI changes, no engine motion/depth fabricated.
#pragma once
#if defined(__ANDROID__)
#include "vka.h"
int vka_gsr2_try(VkCommandBuffer cb,vka_img *src,vka_img *dst,
                 int source_is_sqrt,uint64_t frame,
                 int srcid,uint8_t srcdim,int samplerid);
#endif
