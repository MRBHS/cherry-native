// EVOLVED: 273 — §13.3: a 3D texture sampled as a 2D array through a 2D-array shadow of its slices (vka_tex.c arr3d_shadow / arr3d_refresh). Header-only decisions for
// dm/gfx/tests/t_arr3d.c: which bindings take the shadow, when it is copied again, and the slice-to-layer map of the copy (slice z of the volume is layer z of the array,
// so a 2D-array fetch at (u, v, layer) reads what a 3D fetch at (u, v, slice = layer) reads)
#pragma once
#include <stdint.h>
#include <stddef.h>

enum { VKA3_MAX = 16 };
// A sampled (not storage) single-sample colour 3D image a binding wants as a 2D array, the switch on
static inline int vka3_wants(int on, int storage, int img3d, int want_array, uint32_t samples, int colour) { return on && !storage && img3d && want_array && samples <= 1 && colour; }
// Copied again when new, or the volume was written by the GPU or uploaded since the last copy
static inline int vka3_stale(int fresh, uint64_t wr_copied, uint64_t stamp_copied, uint64_t wr_now, uint64_t stamp_now) { return fresh || wr_now != wr_copied || stamp_now != stamp_copied; }
// The slot of a volume by serial in a table of n entries of `stride` bytes whose first member is the serial (-1: none)
static inline int vka3_find(const uint64_t *first, size_t stride, int n, uint64_t serial) {
    for (int k = 0; k < n; k++) if (*(const uint64_t *)((const char *)first + (size_t)k * stride) == serial) return k;
    return -1;
}
// The copy: texel (x, y, z) of the volume to texel (x, y) of layer z
static inline void vka3_copy(const uint32_t *vol, uint32_t w, uint32_t h, uint32_t d, uint32_t *arr) {
    for (uint32_t z = 0; z < d; z++) for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) arr[((size_t)z * h + y) * w + x] = vol[((size_t)z * h + y) * w + x];
}
