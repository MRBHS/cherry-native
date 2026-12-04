// EVOLVED: 273 — DM_VK_UNUSED_COLOR (the idea of erickmendes22/Swap2-Native@dbdc11c, rewritten for this replay's rp_begin): the decisions, header-only so
// dm/host/tests/t_android_ucolor.c runs them. A draw may ask for its pass without colour views when it has a depth target, masks every colour channel, has no
// alpha-to-coverage, writes no memory and no NaN scan runs; the pass drops them only when it is clean: a depth or stencil attachment, one sample, every bound colour
// attachment LOAD and STORE (a clear, a discard or MSAA keeps the targets). Unbinding a colour view the draws never write changes no pixel: the tile keeps no colour
// for the pass and the targets keep what they held (Vulkan: a NULL imageView in VkRenderingAttachmentInfo is no attachment; writes to it are discarded)
#pragma once

static inline int vkuc_draw_omits(int on, int refused, int has_depth_target, unsigned chmask, int a2c, int writes_memory, int nanscan) {
    return on && !refused && has_depth_target && !chmask && !a2c && !writes_memory && !nanscan;
}
// How many colour views the pass leaves unbound (0: none, the pass keeps its targets)
static inline int vkuc_pass_omits(int asked, int has_depth, int samples, int n, const int *view, const int *load, const int *store) {
    if (!asked || !has_depth || samples != 1 || n <= 0) return 0;
    int bound = 0;
    for (int i = 0; i < n; i++) if (view[i]) { bound++; if (!load[i] || !store[i]) return 0; }
    return bound;
}
