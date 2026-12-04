// The store of ndsr_easu.comp / ndsr_rcas.comp (vka_draw.c, DM_VK_NDSR): into the game's output image as floats (its B10G11R11 storage view), into the replay's RGBA16F
// intermediate (NDSR_MID), or, where B10G11R11 has no storage use (Adreno with Qualcomm's driver), as the texel's packed 32-bit word through an R32_UINT view of the same
// image (NDSR_PACKED). SQ (specialization constant 0): the colour is squared on the way out: agl's light upscaler (agl_ndsr_vr_light) gets sqrt(colour) as its input
// (its pre-pass a335c1db6270c355 packs it as RGB9E5) and writes the colour, so the passes work on the sqrt values, the space FSR expects (close to gamma 2), and square at the end
layout(constant_id = 0) const bool SQ = false;
// EVOLVED: 273 — every store keeps the colour finite (DM_VK_NAN_GUARD's upscaler half): NaN and infinity become 0 and the rest is held under 65000 (half's and B10G11R11's
// largest), so one non-finite texel cannot spread through the bloom and the exposure the game measures from this picture (Ocarina of Time's white foliage spots with FSR 1
// on Qualcomm's driver). clamp() and min() of a NaN are undefined in SPIR-V (FMin / FMax): the test is explicit
vec3 ndsr_finite(vec3 c, float lo) {
    bvec3 bad = bvec3(isnan(c.r) || isinf(c.r), isnan(c.g) || isinf(c.g), isnan(c.b) || isinf(c.b));
    c = mix(c, vec3(0.0), bad);
    return clamp(c, vec3(lo), vec3(65000.0));
}
#if defined(NDSR_PACKED)
layout(set = 0, binding = 1, r32ui) uniform writeonly uimage2D dst;
// B10G11R11_UFLOAT from a half's bits: the same exponent bias (15), the mantissa rounded to 6 (5) bits; a carry into the exponent is the right rounding; clamped below infinity
uint ndsr_uf(float v, uint drop, uint maxv) {
    uint h = packHalf2x16(vec2(v, 0.0)) & 0x7fffu;   // (v finite and in [0, 65000]: ndsr_finite)
    return min((h + (1u << (drop - 1u))) >> drop, maxv);
}
void ndsr_store(ivec2 p, vec3 c) {
    if (SQ) c *= c;
    c = ndsr_finite(c, 0.0);
    imageStore(dst, p, uvec4(ndsr_uf(c.r, 4u, 0x7bfu) | ndsr_uf(c.g, 4u, 0x7bfu) << 11 | ndsr_uf(c.b, 5u, 0x3dfu) << 22, 0u, 0u, 0u));
}
#elif defined(NDSR_MID)
layout(set = 0, binding = 1, rgba16f) uniform writeonly image2D dst;
void ndsr_store(ivec2 p, vec3 c) { if (SQ) c *= c; imageStore(dst, p, vec4(ndsr_finite(c, -65000.0), 1.0)); }   // (RGBA16F: signed, kept as it is for RCAS, finite)
#else
layout(set = 0, binding = 1, r11f_g11f_b10f) uniform writeonly image2D dst;
// As the packed store: no negative (an unsigned float format's conversion of one is not defined), no NaN or infinity (one spreads through every later blur and average)
void ndsr_store(ivec2 p, vec3 c) { if (SQ) c *= c; imageStore(dst, p, vec4(ndsr_finite(c, 0.0), 1.0)); }
#endif
