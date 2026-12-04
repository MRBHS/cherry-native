// EVOLVED: 288 part F — DM_DIAG_LEVEL (read at the device's start; default 0 on every preset): what the measurements cost. 0: only the basic pace lines, "288 config",
// "[m] latency", "[m] frames", "tadpf", [RED] lines and failures; every other "[m]" line and every counter that exists only for them (per draw, dispatch, query, texture,
// submission, fault), the GPU clock calibration's window and fallback samples, the sysfs clock samples on the present path and the GPU spike capture are off: their
// sites test vka_diag_level once (a global int, a predictable branch). 1: everything as 287 plus the 288 lines. 2: as 1, the spike capture without its limit of 3.
// No decision of the engine reads it: ADPF, busy wait, pacing, the memory pressure release and the caches use the same data at every level (their data is never a
// diagnostic counter). Explicit diagnostic switches (DM_VK_MEM_DIAG, DM_VK_REPASS_DIAG, DM_VK_GPUPROF*, DM_VK_QS_TRACE, DM_VK_PARTLOG) work at any level.
// Free of Vulkan for the host test t_android_diag
#pragma once
#include <string.h>
extern int vka_diag_level;
#define VKA_DIAG (__builtin_expect(vka_diag_level != 0, 0))
// The "[m]" lines printed at a level
static inline int diag_line_on(int level, const char *name) { return level >= 1 || !strcmp(name, "latency") || !strcmp(name, "frames"); }
// The GPU spike captures allowed in a run at a level (explicit DM_VK_GPUPROF_SPIKE: as level 1)
static inline int diag_spike_max(int level, int explicit_on) { return level >= 2 ? 1 << 30 : level >= 1 || explicit_on ? 3 : 0; }
