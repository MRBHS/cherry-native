// DEF-B M1: when a sparse residency image is worth making, decided by the levels it would bind tile by tile, on every path that makes one (vka_tex.c res_candidate and
// img_create_). The tiled levels are NVN's tiled levels from the image's base, cut at the driver's mip tail (VkSparseImageMemoryRequirements.imageMipTailFirstLod).
// One tiled level or none: the image is (nearly) all mip tail, which is bound whole at creation. Mario Kart World on the Adreno 891.14 driver (log mariokart891driver):
// serial 31568 1024x1024 x68 from level 3, NVN tiled levels 4 from there but the driver's mip tail from level 1, "1 levels by tile", then a fault in vkQueueBindSparse
// reading 0x8 inside the driver. Such an image goes to the capped dense image (dense_floor) instead
#pragma once
#include <stdint.h>

// The levels bound tile by tile: NVN's tiled levels left from base (ntl_from_base, <= 0: none) cut at the driver's first mip tail level (mtfl, image levels counted from base)
static inline uint32_t vks_rule_tiled(int ntl_from_base, uint32_t mtfl, uint32_t levels) {
    uint32_t t = ntl_from_base > 0 ? (uint32_t)ntl_from_base : 0, m = mtfl < levels ? mtfl : levels;
    return t < m ? t : m;
}
// A residency image only with two tiled levels or more
static inline int vks_rule_worth(uint32_t tiled) { return tiled >= 2; }
