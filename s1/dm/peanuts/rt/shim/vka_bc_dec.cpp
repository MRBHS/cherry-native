// CPU decode of BCn textures for devices whose Vulkan driver has no BC formats (Mali, PanVK): the Vulkan replay (vka_tex.c) deswizzles the
// guest's blocks and calls this to expand one slice into the substituted uncompressed format (RGBA8, R8, RG8 or RGBA16F).
#include <cstddef>
#include <cstdint>
#include "bc_decoder.h"

// nf: the NVN format (0x41..0x50). src: the slice's blocks, src_pitch bytes per block row. dst: w * h texels of the decoded format, packed rows.
extern "C" int vka_bc_decode(int nf, const uint8_t *src, size_t src_pitch, uint8_t *dst, uint32_t w, uint32_t h) {
    size_t bsz, obpp;
    switch (nf) {
    case 0x41: case 0x45: bsz = 8; obpp = 4; break;    // BC1
    case 0x42: case 0x46: bsz = 8; obpp = 4; break;
    case 0x43: case 0x47: case 0x44: case 0x48: case 0x4D: case 0x4E: bsz = 16; obpp = 4; break;   // BC2, BC3, BC7
    case 0x49: case 0x4A: bsz = 8; obpp = 1; break;    // BC4
    case 0x4B: case 0x4C: bsz = 16; obpp = 2; break;   // BC5
    case 0x4F: case 0x50: bsz = 16; obpp = 8; break;   // BC6H
    default: return -1;
    }
    size_t pitch = (size_t)w * obpp; uint32_t bx = (w + 3) / 4, by = (h + 3) / 4;
    for (uint32_t j = 0; j < by; j++) {
        const uint8_t *row = src + (size_t)j * src_pitch;
        for (uint32_t i = 0; i < bx; i++) {
            const uint8_t *b = row + (size_t)i * bsz; uint8_t *o = dst + (size_t)j * 4 * pitch + (size_t)i * 4 * obpp;
            size_t x = (size_t)i * 4, y = (size_t)j * 4;
            switch (nf) {
            case 0x41: case 0x42: case 0x45: case 0x46: bcn::DecodeBc1(b, o, x, y, w, h); break;
            case 0x43: case 0x47: bcn::DecodeBc2(b, o, x, y, w, h); break;
            case 0x44: case 0x48: bcn::DecodeBc3(b, o, x, y, w, h); break;
            case 0x49: case 0x4A: bcn::DecodeBc4(b, o, x, y, w, h, nf == 0x4A); break;
            case 0x4B: case 0x4C: bcn::DecodeBc5(b, o, x, y, w, h, nf == 0x4C); break;
            case 0x4F: case 0x50: bcn::DecodeBc6(b, o, x, y, w, h, nf == 0x4F); break;
            default: bcn::DecodeBc7(b, o, x, y, w, h); break;
            }
        }
    }
    if (nf == 0x41 || nf == 0x45) for (size_t k = 0; k < (size_t)w * h; k++) dst[k * 4 + 3] = 0xff;   // BC1 RGB: no alpha
    return 0;
}
