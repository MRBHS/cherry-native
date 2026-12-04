// EVOLVED: 273 — DM_VK_ATTACHMENT_PARTS (the idea of erickmendes22/Swap2-Native@dbdc11c, rewritten for this replay's pass end): the barrier after a render pass whose draws
// wrote no memory (no storage buffer or image store, no claim: R.swrite 0) and took no game barrier inside it needs no ALL_COMMANDS producer. Its only writes are the
// attachments it bound, so the source access is the attachment writes of the bound classes (colour, depth / stencil), and the source stages are all graphics stages, which
// also orders every read the pass made (uniforms, samples, vertex fetch) before later writes to them (the inline uniform copies right after the pass: ub_flush). Earlier
// compute and transfer work still in flight is no longer waited for. Off, a NaN scan, shader writes or a game barrier in the pass keep the full barrier. The c0 copy
// before an indirect dispatch takes the transfer-write barrier. Header-only for dm/host/tests/t_android_attparts.c
#pragma once
#include <stdint.h>

#ifndef VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT
#define VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT 0x00008000u
#define VK_PIPELINE_STAGE_ALL_COMMANDS_BIT 0x00010000u
#define VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT 0x00000100u
#define VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT 0x00000400u
#define VK_ACCESS_MEMORY_READ_BIT 0x00008000u
#define VK_ACCESS_MEMORY_WRITE_BIT 0x00010000u
#endif

typedef struct { uint32_t src_stages, src_access; int narrowed; } vkap_bar;
static inline vkap_bar vkap_pass_end(int on, int nanscan, int shader_writes, int game_barrier_in_pass, int color_bound, int depth_bound) {
    vkap_bar b = {VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_ACCESS_MEMORY_WRITE_BIT, 0};
    if (!on || nanscan || shader_writes || game_barrier_in_pass) return b;
    uint32_t acc = (color_bound ? VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT : 0) | (depth_bound ? VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT : 0);
    if (!acc) acc = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;   // (nothing bound: both, as an execution dependency it costs nothing more)
    return (vkap_bar){VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT, acc, 1};
}
