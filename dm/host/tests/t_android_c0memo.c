// EVOLVED: 286 item 4 — the dispatches' c0 memo (dm/gfx/vk_android/vka_c0memo.h) on a model of the GPU: repeated direct dispatches with the same bytes bind the same span;
// another count is another span; an indirect dispatch's counts are copied into the span it binds right before it runs, so each one reads the counts it was given, never
// an earlier dispatch's, also when two indirect dispatches share a span; with the memo off every dispatch takes a fresh span (the 285 path)
#define C0M_BYTES 0x300
#include "../../gfx/vk_android/vka_c0memo.h"
#include <stdio.h>
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
enum { OFF = 0x200, OFF2 = 4, SZ = C0M_BYTES };
static uint8_t spans[256][SZ]; static int nspan;   // the submission's scratch
static c0m_way dir[C0M_WAYS], ind[C0M_WAYS]; static uint64_t tick;
static int bad, fresh;
static void fill(uint8_t *b, uint64_t ssbo, uint32_t x, uint32_t y, uint32_t z) { memset(b, 0, SZ); memcpy(b + 0x10, &ssbo, 8); uint32_t c[3] = {x, y, z}; memcpy(b + OFF, c, 12); }
// one dispatch: returns the counts the shader reads (the span's at OFF when it runs)
static void dispatch(int memo, int indirect, uint64_t ssbo, uint32_t x, uint32_t y, uint32_t z, uint32_t got[3], int *span) {
    uint8_t b[SZ]; fill(b, ssbo, indirect ? 0 : x, indirect ? 0 : y, indirect ? 0 : z);
    int s = -1;
    if (memo) {
        c0m_way *w = indirect ? ind : dir; c0m_key(b, indirect, 0, OFF, OFF2); uint64_t h = c0m_hash(b, SZ); int lru;
        int k = c0m_find(w, C0M_WAYS, b, SZ, h, &tick, &lru);
        if (k >= 0) s = (int)w[k].span; else { s = nspan++; memcpy(spans[s], b, SZ); c0m_put(&w[lru], b, SZ, h, (uint64_t)s, &tick); fresh++; }
    } else { s = nspan++; memcpy(spans[s], b, SZ); fresh++; }
    if (indirect) { uint32_t c[3] = {x, y, z}; memcpy(spans[s] + OFF, c, 12); }   // the GPU's copy of the counts, after the settle, before the dispatch
    memcpy(got, spans[s] + OFF, 12); *span = s;
}
int main(void) {
    uint32_t g[3]; int s1, s2, s3;
    dispatch(1, 0, 0x1000, 8, 4, 1, g, &s1); dispatch(1, 0, 0x1000, 8, 4, 1, g, &s2);
    CHECK(s1 == s2, "repeated direct dispatches: spans %d and %d", s1, s2);
    for (int i = 0; i < 100; i++) dispatch(1, 0, 0x1000, 8, 4, 1, g, &s3);
    CHECK(s3 == s1 && fresh == 1, "100 more: %d fresh spans", fresh);
    dispatch(1, 0, 0x1000, 9, 4, 1, g, &s3); CHECK(s3 != s1 && g[0] == 9, "another count: span %d, x %u", s3, g[0]);
    dispatch(1, 0, 0x2000, 8, 4, 1, g, &s3); CHECK(s3 != s1, "another buffer shared a span");
    // indirect: the same fixed part, other counts: one span, each reads its own counts
    int f0 = fresh, si[6];
    for (int i = 0; i < 6; i++) { dispatch(1, 1, 0x1000, 10 + i, 2, 1, g, &si[i]); CHECK(g[0] == (uint32_t)(10 + i) && g[1] == 2, "indirect %d read %u,%u (old counts)", i, g[0], g[1]); }
    CHECK(fresh == f0 + 1 && si[5] == si[0], "indirect fixed part not reused (%d fresh)", fresh - f0);
    CHECK(si[0] != s1, "an indirect shared a direct's span");
    // a direct after the indirects still reads its CPU counts (its span was never an indirect's)
    dispatch(1, 0, 0x1000, 8, 4, 1, g, &s3); CHECK(s3 == s1 && g[0] == 8 && g[1] == 4, "direct after indirects read %u,%u", g[0], g[1]);
    // off: a fresh span each
    int f1 = fresh; for (int i = 0; i < 5; i++) dispatch(0, 0, 0x1000, 8, 4, 1, g, &s3); CHECK(fresh == f1 + 5, "off reused");
    for (int i = 0; i < 3; i++) { dispatch(0, 1, 0x1000, 20 + i, 1, 1, g, &s3); CHECK(g[0] == (uint32_t)(20 + i), "off: indirect read %u", g[0]); }
    if (bad) { fprintf(stderr, "t_android_c0memo: FAIL (%d)\n", bad); return 1; }
    printf("t_android_c0memo: ok (%d spans)\n", nspan); return 0;
}
