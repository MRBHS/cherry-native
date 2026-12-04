// EVOLVED: 286 item 5 — DM_VK_STORAGE_VIEW_MEMO=2: the storage view memo keyed by the image, not by the texture ID (vka_tex.c storage_view_rec2), free of Vulkan for the
// host test t_android_vsmemo2. The game registers the same images under new texture IDs every frame (285: 4,096 of 4,096 entries, ~9,500 real evictions a window, ~34
// new keys a frame), so a key of (ID, dimension, storage flags) never repeats. The key here is what the view is made from: the image object and its VkImage, the
// texture's serial, two independent 64-bit hashes of the registration's view-relevant fields (the texture descriptor, its storage and size, the swizzle, the
// registration's view: format, target, levels, layers; image or texture slot), the shader's dimension and the storage flags. Validation as in 285: the serial still maps
// to that image object with that VkImage (a remade or destroyed image misses). 1,024 sets of 4 ways, LRU; evictions counted
#pragma once
#include <stdint.h>
#include <string.h>
#define VS2_WAYS 4
#define VS2_SETS 1024
typedef struct { uint64_t im, img, serial, h1, h2; uint8_t dim; int st; } vs2_key;
typedef struct { vs2_key k; uint64_t v, used; int valid, id; } vs2_ent;   // id: the texture ID the view was last bound under (its pool slot written)
typedef struct { vs2_ent e[VS2_WAYS * VS2_SETS]; uint64_t tick, evictions, puts; } vs2_tab;
static inline void vs2_hash(const void *p, size_t n, uint64_t *h1, uint64_t *h2) {   // FNV-1a and a multiply-xorshift mix over the same bytes
    const uint8_t *b = (const uint8_t *)p; uint64_t a = *h1 ? *h1 : 1469598103934665603ull, c = *h2 ? *h2 : 0x9E3779B97F4A7C15ull;
    for (size_t i = 0; i < n; i++) { a ^= b[i]; a *= 1099511628211ull; c = (c ^ b[i]) * 0xBF58476D1CE4E5B9ull; c ^= c >> 31; }
    *h1 = a; *h2 = c;
}
static inline uint32_t vs2_set(const vs2_key *k) { uint64_t x = k->im * 0x9E3779B97F4A7C15ull ^ k->h1 ^ ((uint64_t)k->dim << 56) ^ ((uint64_t)(uint32_t)k->st << 40); x ^= x >> 29; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 32; return (uint32_t)(x % VS2_SETS); }
static inline int vs2_eq(const vs2_key *a, const vs2_key *b) { return a->im == b->im && a->img == b->img && a->serial == b->serial && a->h1 == b->h1 && a->h2 == b->h2 && a->dim == b->dim && a->st == b->st; }
static inline vs2_ent *vs2_find(vs2_tab *t, const vs2_key *k) {
    vs2_ent *s = &t->e[vs2_set(k) * VS2_WAYS];
    for (int w = 0; w < VS2_WAYS; w++) if (s[w].valid && vs2_eq(&s[w].k, k)) { s[w].used = ++t->tick; return &s[w]; }
    return NULL;
}
static inline vs2_ent *vs2_put(vs2_tab *t, const vs2_key *k, uint64_t v, int id) {
    vs2_ent *s = &t->e[vs2_set(k) * VS2_WAYS], *m = &s[0];
    for (int w = 0; w < VS2_WAYS; w++) { if (s[w].valid && vs2_eq(&s[w].k, k)) { m = &s[w]; break; } if (!s[w].valid) { m = &s[w]; break; } if (s[w].used < m->used) m = &s[w]; }
    if (m->valid && !vs2_eq(&m->k, k)) t->evictions++;
    *m = (vs2_ent){*k, v, ++t->tick, 1, id}; t->puts++;
    return m;
}
static inline void vs2_forget_image(vs2_tab *t, uint64_t im) { for (int i = 0; i < VS2_WAYS * VS2_SETS; i++) if (t->e[i].valid && t->e[i].k.im == im) t->e[i].valid = 0; }
