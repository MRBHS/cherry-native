// EVOLVED: 285 item 6 — the segment memo's ways for dispatches (dm/gfx/vk_android/vka_segmemo.h): 4 dispatch programs whose c2 bytes alternate in one submission all hit
// after their first fill (283's single entry hit none of them), bytes are compared in full before a reuse (a hash collision is not a hit), and a miss is classified with
// the handle word that changed
#include "../../gfx/vk_android/vka_segmemo.h"
#include <stdio.h>

#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
enum { SZ = 2560, W = 4 };
static uint8_t mem[W][SZ]; static int valid[W]; static uint64_t used[W], hs[W], tick;

static int lookup(const uint8_t *fill, int ways, int *kind, int *word) {   // the memo's path: bytes compared, else a way filled; 1 on a hit
    const uint8_t *bp[W] = {mem[0], mem[1], mem[2], mem[3]}; uint64_t hh = segm_hash(fill, SZ);
    int w = segm_bytes_match(valid, hs, bp, ways, hh, fill, SZ);
    if (w >= 0) { used[w] = ++tick; return 1; }
    int mru = -1; for (int i = 0; i < ways; i++) if (valid[i] && (mru < 0 || used[i] > used[mru])) mru = i;
    *kind = segm_classify(mru, 0, mru >= 0 ? mem[mru] : NULL, fill, SZ, word);
    int l = segm_lru(valid, used, ways); memcpy(mem[l], fill, SZ); hs[l] = hh; valid[l] = 1; used[l] = ++tick; return 0;
}

int main(void) {
    int bad = 0; static uint8_t prog[4][SZ];
    for (int p = 0; p < 4; p++) { memset(prog[p], 0, SZ); for (int k = 0; k < 8; k++) { uint64_t h = 0x1000u * (p + 1) + k; memcpy(prog[p] + 8 * (16 + k), &h, 8); } }
    int hits = 0, kind = -1, word = -1, kinds[SEGM_NK] = {0};
    for (int i = 0; i < 400; i++) { if (lookup(prog[i % 4], 4, &kind, &word)) hits++; else kinds[kind]++; }
    CHECK(hits == 396, "4 programs alternating, 4 ways: %d hits of 400 (396 expected)", hits);
    CHECK(kinds[SEGM_EMPTY] == 1 && kinds[SEGM_BOTH] == 3, "the 4 first fills: 1 empty, 3 changed (%d, %d)", kinds[SEGM_EMPTY], kinds[SEGM_BOTH]);
    // 1 way (283): every one misses
    memset(valid, 0, sizeof valid); hits = 0; for (int i = 0; i < 400; i++) hits += lookup(prog[i % 4], 1, &kind, &word);
    CHECK(hits == 0, "1 way, 4 programs alternating: %d hits (0 expected)", hits);
    // a miss names the word that changed: handle slot 21 of program 0
    memset(valid, 0, sizeof valid); lookup(prog[0], 4, &kind, &word); static uint8_t ch[SZ]; memcpy(ch, prog[0], SZ); ch[8 * 21] ^= 1;
    CHECK(!lookup(ch, 4, &kind, &word) && kind == SEGM_BOTH && word == 21, "the changed handle word: kind %d word %d (2, 21 expected)", kind, word);
    // the same stamp and other bytes: bytes only; the same bytes: stamp only
    CHECK(segm_classify(0, 1, prog[0], ch, SZ, &word) == SEGM_BYTES_ONLY && word == 21, "stamp the same, bytes changed: bytes only");
    CHECK(segm_classify(0, 0, prog[0], prog[0], SZ, &word) == SEGM_STAMP_ONLY && word == -1, "stamp changed, bytes the same: stamp only");
    // the hash is not trusted: two fills with the same hash and other bytes do not match
    { const uint8_t *bp[W] = {mem[0], mem[1], mem[2], mem[3]}; uint64_t hx[W] = {segm_hash(prog[1], SZ), 0, 0, 0}; int vx[W] = {1, 0, 0, 0};
      memcpy(mem[0], prog[2], SZ); CHECK(segm_bytes_match(vx, hx, bp, 4, segm_hash(prog[1], SZ), prog[1], SZ) < 0, "a hash match with other bytes is not reused"); }
    if (bad) { fprintf(stderr, "t_android_segmemo: FAIL (%d)\n", bad); return 1; }
    printf("t_android_segmemo: ok (4 ways: 396 of 400; 1 way: 0)\n"); return 0;
}
