// EVOLVED: 280 item 9 / 281 item 3 — the draw cache (dm/gfx/vk_android/vka_drawcache.h): on a synthetic stream of draws with state changes alternating between the
// fields the key reads (blend, programs, pass formats, texture classes, topology), the key a draw gets with the cache on is the key built from scratch, for every draw;
// a key the size of vka_gkey (about 990 bytes: 280 kept at most 512 and so never hit) is kept; a frame that alternates a few programs hits once each is known
#include "../../gfx/vk_android/vka_drawcache.h"
#include <stdio.h>
#include <stdlib.h>

typedef struct { uint64_t h[124]; int variant; } key_t_;   // a stand-in for vka_gkey (992 bytes): any deterministic function of the inputs
static void build(const vkdc_in *in, key_t_ *k) {
    memset(k, 0, sizeof *k);
    const unsigned char *p = (const unsigned char *)in;
    for (size_t i = 0; i < sizeof *in; i++) { k->h[i % 124] = k->h[i % 124] * 1099511628211ull ^ p[i]; }
    k->variant = (int)(in->cf[0] ^ in->sh[1] ^ in->topo) & 7;
}
static unsigned rnd(void) { static unsigned s = 12345; s = s * 1103515245u + 12345u; return s >> 8; }
static vkdc c;

static int run(vkdc_in *cur, int n, int alternate, int *hits) {
    int bad = 0;
    for (int d = 0; d < n; d++) {
        if (alternate) { cur->sh[0] = 1 + d % 6; cur->sh[1] = 11 + d % 6; cur->s_pso = 100 + (uint64_t)(d % 3); }   // a scene: six programs in turn, three blend states
        else switch (rnd() % 8) {
        case 0: cur->s_pso = 1000 + rnd() % 64; break;   // a state record (a new stamp)
        case 5: cur->chmask = rnd() % 3; break;   // the prepass edit
        case 1: cur->sh[rnd() % 8] = rnd() % 4; break;
        case 2: cur->cf[rnd() % 8] = rnd() % 3; cur->ncolor = 1 + rnd() % 8; break;
        case 3: cur->tex_u[rnd() % 5] = rnd() % 2; break;
        case 4: cur->topo = rnd() % 3; break;
        default: break;
        }
        key_t_ fresh, got; build(cur, &fresh);
        uint64_t h = vkdc_hash(cur); const vkdc_ent *e = vkdc_find(&c, cur, h);
        if (e) { memcpy(&got, e->key, sizeof got); got.variant = e->variant; (*hits)++; }
        else { build(cur, &got); if (!vkdc_store(&c, cur, h, &got, sizeof got, got.variant)) { fprintf(stderr, "a %zu-byte key was not kept\n", sizeof got); bad++; } }
        if (memcmp(&got, &fresh, sizeof got)) { if (bad++ < 4) fprintf(stderr, "draw %d: the cached key differs\n", d); }
    }
    return bad;
}

int main(void) {
    vkdc_in cur; memset(&cur, 0, sizeof cur);
    int h1 = 0, h2 = 0, n = 20000;
    int bad = run(&cur, n, 0, &h1);
    vkdc_clear(&c); memset(&cur, 0, sizeof cur);
    bad += run(&cur, 6000, 1, &h2);
    if (h2 < 6000 - 18) { fprintf(stderr, "alternating programs: %d of 6000 hits (18 keys to learn)\n", h2); bad++; }
    vkdc_clear(&c); if (vkdc_find(&c, &cur, vkdc_hash(&cur))) { fprintf(stderr, "a cleared cache hit\n"); bad++; }
    unsigned char big[VKDC_KEY_MAX + 1] = {0}; if (vkdc_store(&c, &cur, vkdc_hash(&cur), big, sizeof big, 0)) { fprintf(stderr, "a key over the room was kept\n"); bad++; }
    if (bad || h1 == 0) { fprintf(stderr, "t_android_drawcache: FAIL (%d bad, %d / %d hits)\n", bad, h1, h2); return 1; }
    printf("t_android_drawcache: ok (random stream %d of %d from the cache; alternating programs %d of 6000; every key equal)\n", h1, n, h2);
    return 0;
}
