// EVOLVED: 273 — DM_NVN_PARTIAL_UPLOAD (seedds/nxnative's pkg_written, Metal there, written again for this texture cache): a texture of several layers or levels whose
// pages the CPU wrote is re-uploaded by (level, layer) piece: each layer's level lies in a byte range of its own in the storage (nvn_tex.c), so only the pieces with a page
// written since the image's stamp are read, deswizzled and copied. Ocarina of Time fills a 1800x1380x8 RGBA8 array layer by layer while it draws with it (on Metal: 13 whole
// 38.5 MB uploads in 6 frames for 3-936 of its 2,466 pages each). Header-only for dm/host/tests/t_android_partup.c
#pragma once
#include <stdint.h>
#include <stdlib.h>

typedef int (*vkpu_dirty_fn)(void *ctx, uint64_t off, uint64_t len);   // a page in storage bytes [off, off + len) written since the stamp
// need[lv * layers + ly] = 1 for each piece to upload; *nup of them. 0 = the layout does not say (the caller uploads the whole texture). level_off[lv] for lv in 0..levels:
// the level's offset within a layer, level_off[levels] = the layer's size; layer_size * layers must be the storage's size
static inline int vkpu_need(unsigned levels, unsigned layers, const uint64_t *level_off, uint64_t layer_size, uint64_t size, vkpu_dirty_fn dirty, void *ctx,
                            uint8_t *need, unsigned *nup) {
    *nup = 0;
    if (!levels || levels > 16 || !layers || !layer_size || (uint64_t)layers * layer_size != size || level_off[levels] != layer_size) return 0;
    for (unsigned l = 0; l < levels; l++) if (level_off[l + 1] < level_off[l]) return 0;
    for (unsigned y = 0; y < layers; y++) {
        uint64_t base = (uint64_t)y * layer_size;
        if (!dirty(ctx, base, layer_size)) { for (unsigned l = 0; l < levels; l++) need[l * layers + y] = 0; continue; }
        for (unsigned l = 0; l < levels; l++) {
            uint64_t a = level_off[l], b = level_off[l + 1];
            need[l * layers + y] = (uint8_t)(b == a || dirty(ctx, base + a, b - a));
            *nup += need[l * layers + y];
        }
    }
    return 1;
}
