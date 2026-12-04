// EVOLVED: 273 — DM_NVN_PARTIAL_UPLOAD (vka_partup.h): which (level, layer) pieces of a texture are read again. A model storage of 8 layers of 4 levels with a page map:
// writing one page reads exactly the piece(s) that page lies in; a write in a layer's padding past its last level reads that level; a layout that does not add up (layers x
// layer size != storage, levels out of order) says "whole texture"; nothing written, nothing read; Ocarina's 1800x1380x8 case: a write in one layer reads 1 of 8 pieces
#include "../vk_android/vka_partup.h"
#include <stdio.h>
#include <string.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { PG = 4096 };
static uint8_t pages[1 << 16];
static int dirty(void *c, uint64_t off, uint64_t len) { (void)c; for (uint64_t p = off / PG; p <= (off + len - 1) / PG; p++) if (pages[p]) return 1; return 0; }

int main(void) {
    // 8 layers of 4 levels: level offsets 0, 64K, 80K, 84K, layer size 88K (a page of padding)
    uint64_t off[5] = {0, 65536, 81920, 86016, 90112}; uint64_t ls = 90112, size = ls * 8; uint8_t need[64]; unsigned n;
    memset(pages, 0, sizeof pages);
    CHECK(vkpu_need(4, 8, off, ls, size, dirty, NULL, need, &n) && n == 0, "nothing written: nothing read (%u)", n);
    pages[(3 * ls + 70000) / PG] = 1;   // layer 3, level 1
    CHECK(vkpu_need(4, 8, off, ls, size, dirty, NULL, need, &n) && n == 1 && need[1 * 8 + 3], "one page: its piece (%u)", n);
    memset(pages, 0, sizeof pages); pages[(5 * ls + 88000) / PG] = 1;   // layer 5, in the last level's page / the padding
    CHECK(vkpu_need(4, 8, off, ls, size, dirty, NULL, need, &n) && n >= 1 && need[3 * 8 + 5], "a write past the last level reads that level (%u)", n);
    memset(pages, 0, sizeof pages); for (uint64_t p = 0; p < size / PG + 1; p++) pages[p] = 1;
    CHECK(vkpu_need(4, 8, off, ls, size, dirty, NULL, need, &n) && n == 32, "every page: every piece (%u)", n);
    CHECK(!vkpu_need(4, 8, off, ls, size + 1, dirty, NULL, need, &n), "layers x layer size != storage: whole");
    uint64_t bad[5] = {0, 65536, 61440, 86016, 90112};
    CHECK(!vkpu_need(4, 8, bad, ls, size, dirty, NULL, need, &n), "levels out of order: whole");
    uint64_t short_[5] = {0, 65536, 81920, 86016, 86016};
    CHECK(!vkpu_need(4, 8, short_, ls, size, dirty, NULL, need, &n), "the last level not running to the layer's end: whole");
    // Ocarina's array: 1800x1380 RGBA8 x 8, one level (9,936,000 bytes a layer); a write of 3 pages in layer 6
    uint64_t L = 1800ull * 1380 * 4, o1[2] = {0, L}; memset(pages, 0, sizeof pages);
    for (int k = 0; k < 3; k++) pages[(6 * L + 8192 + 4096 * (uint64_t)k * 100) / PG] = 1;   // (inside the layer: its first page is shared with layer 5, which a write there reads too)
    CHECK(vkpu_need(1, 8, o1, L, L * 8, dirty, NULL, need, &n) && n == 1 && need[6], "Ocarina's array: 1 of 8 layers (%u)", n);
    printf("partial upload: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
