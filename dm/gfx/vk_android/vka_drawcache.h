// EVOLVED: 280 item 9 / 281 item 3 — the draw's pipeline-key cache (DM_VK_DRAW_CACHE, live from the next submission, default 1), the concept of nxnative (seedds)
// 25346cb0 / 63611f3e (Metal) applied to vka_draw.c: the part of the pipeline key built from the bound state (the blend, colour, mask, polygon and multisample records,
// the programs, the pass's formats, the texture classes) is kept with what it was built from, and reused when those are the same. Header-only and Vulkan-free so
// dm/host/tests/t_android_drawcache.c runs it without a device. The inputs are compared, not trusted: vkdc_in is the whole of what the cached part reads, by value.
// 281: the 280 cache never hit ("key reused 0 %" on every run): it kept one key of at most 512 bytes and vka_gkey is about 990, so vkdc_store refused every key and
// the cache stayed empty. Now the key's room is VKDC_KEY_MAX (vka_draw.c asserts vka_gkey fits) and the cache is a table of VKDC_N entries by a hash of the inputs, so
// a frame that alternates programs (nearly every scene) still finds each one's key
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VKDC_KEY_MAX 1280
#define VKDC_N 256
// Pack n bytes of a state field into in->st at *o (0 when it does not fit: the caller then does not use the cache)
static inline int vkdc_put(void *st, size_t cap, size_t *o, const void *p, size_t n) { if (*o + n > cap) return 0; memcpy((unsigned char *)st + *o, p, n); *o += n; return 1; }

typedef struct {
    uint64_t s_pso;              // 282 item 8: vka_dstate.s_pso, the stamp every record the key reads raises (programs, blend / colour / mask / multisample / polygon /
                                 // depth-stencil state, depth clamp, rasterizer discard), in place of 281's 448 bytes of those records compared by value
    uint32_t chmask, rast_discard;   // by value: the prepass edits these two on a copy of the state without a record (vka_draw.c prepass_draw / prepass_side)
    uint64_t sh[8];              // the stages' shaders (pointers)
    uint64_t tex_u[5], tex_s[5]; // the texture classes (tex_masks), computed every draw: they come from the walked texture IDs
    uint64_t fs_sub, claim;      // prepass pixel shader in place of the bound one; the geometry claim words
    uint32_t topo, mesh, vin_dyn;
    uint32_t ncolor, samples, df, sf, omitted;
    uint32_t cf[8], ckind[8];    // the pass's colour formats and their classes
} vkdc_in;

typedef struct { int valid; uint64_t h; vkdc_in in; unsigned char key[VKDC_KEY_MAX]; int variant; } vkdc_ent;
typedef struct { vkdc_ent e[VKDC_N]; } vkdc;

static inline uint64_t vkdc_hash(const vkdc_in *in) {
    const uint64_t *p = (const uint64_t *)(const void *)in; uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < sizeof *in / 8; i++) { h ^= p[i]; h *= 1099511628211ull; h ^= h >> 29; }
    return h | 1;
}
// The entry kept for exactly these inputs (copy its key), or NULL: build the key and store it (vkdc_store)
static inline const vkdc_ent *vkdc_find(const vkdc *c, const vkdc_in *in, uint64_t h) {
    const vkdc_ent *e = &c->e[h % VKDC_N];
    return e->valid && e->h == h && !memcmp(&e->in, in, sizeof *in) ? e : NULL;
}
static inline int vkdc_store(vkdc *c, const vkdc_in *in, uint64_t h, const void *key, size_t n, int variant) {
    vkdc_ent *e = &c->e[h % VKDC_N];
    if (n > sizeof e->key) { e->valid = 0; return 0; }
    e->h = h; e->in = *in; memcpy(e->key, key, n); e->variant = variant; e->valid = 1; return 1;
}
static inline void vkdc_clear(vkdc *c) { for (int i = 0; i < VKDC_N; i++) c->e[i].valid = 0; }
