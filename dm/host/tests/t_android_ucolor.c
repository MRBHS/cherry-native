// EVOLVED: 273 — DM_VK_UNUSED_COLOR (vka_ucolor.h): which draws ask for a pass without colour views and which passes may drop them. Off, nothing changes; on, a
// depth-only draw over a clean single-sampled pass drops every bound view; a colour write, alpha-to-coverage, a storage write, a NaN scan, a refused pipeline, MSAA,
// a pending clear (loadOp CLEAR), a discard (storeOp not STORE) or no depth attachment keep the targets. Then a model of what the pass writes: with every channel masked
// the colour targets hold the same bytes whether their views are bound or not
#include "../../gfx/vk_android/vka_ucolor.h"
#include <stdio.h>
#include <string.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// A 4x4 RGBA8 target drawn by a depth-tested draw: a bound view takes the shader's colour on the channels the mask lets through; an unbound one takes nothing
static void draw(unsigned char *rt, int bound, unsigned mask, const unsigned char rgba[4], const int *depth_pass) {
    for (int p = 0; p < 16; p++) if (depth_pass[p] && bound) for (int c = 0; c < 4; c++) if (mask >> c & 1) rt[p * 4 + c] = rgba[c];
}

int main(void) {
    int v1[2] = {1, 1}, l1[2] = {1, 1}, s1[2] = {1, 1}, lc[2] = {1, 0}, sd[2] = {1, 0}, v0[2] = {0, 0};
    CHECK(!vkuc_draw_omits(0, 0, 1, 0, 0, 0, 0), "off: nothing");
    CHECK(vkuc_draw_omits(1, 0, 1, 0, 0, 0, 0), "on: a depth-only draw asks");
    CHECK(!vkuc_draw_omits(1, 0, 1, 0x000f, 0, 0, 0), "a colour write keeps the views");
    CHECK(!vkuc_draw_omits(1, 0, 1, 0, 1, 0, 0), "alpha-to-coverage keeps them");
    CHECK(!vkuc_draw_omits(1, 0, 1, 0, 0, 1, 0), "a storage write keeps them");
    CHECK(!vkuc_draw_omits(1, 0, 1, 0, 0, 0, 1), "a NaN scan keeps them");
    CHECK(!vkuc_draw_omits(1, 1, 1, 0, 0, 0, 0), "after a refused pipeline: never again");
    CHECK(!vkuc_draw_omits(1, 0, 0, 0, 0, 0, 0), "no depth target");
    CHECK(vkuc_pass_omits(1, 1, 1, 2, v1, l1, s1) == 2, "a clean pass drops both views");
    CHECK(!vkuc_pass_omits(0, 1, 1, 2, v1, l1, s1), "not asked");
    CHECK(!vkuc_pass_omits(1, 0, 1, 2, v1, l1, s1), "no depth attachment");
    CHECK(!vkuc_pass_omits(1, 1, 4, 2, v1, l1, s1), "MSAA");
    CHECK(!vkuc_pass_omits(1, 1, 1, 2, v1, lc, s1), "a pending clear (loadOp CLEAR)");
    CHECK(!vkuc_pass_omits(1, 1, 1, 2, v1, l1, sd), "a discard (storeOp not STORE)");
    CHECK(!vkuc_pass_omits(1, 1, 1, 2, v0, l1, s1), "no bound view: nothing to drop");
    // the picture: same bytes with every channel masked, different only when colour is written (which never asks)
    unsigned char a[64], b[64], shade[4] = {200, 10, 30, 255}; int dp[16];
    for (int i = 0; i < 64; i++) a[i] = b[i] = (unsigned char)(i * 7 + 3);
    for (int i = 0; i < 16; i++) dp[i] = i % 3 != 0;
    draw(a, 1, 0, shade, dp); draw(b, 0, 0, shade, dp);
    CHECK(!memcmp(a, b, sizeof a), "masked draw: bound and unbound targets equal");
    draw(a, 1, 0xf, shade, dp); draw(b, 0, 0xf, shade, dp);
    CHECK(memcmp(a, b, sizeof a) != 0, "a colour write needs the view (why such a draw keeps it)");
    printf("unused colour: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
