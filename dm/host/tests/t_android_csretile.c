// EVOLVED: 273 — DM_VK_OOT_CS_RETILE (vka_csretile.h): when the 8x4x2 launch is taken, and that it runs the same invocations with the same original IDs: for grids
// up to 6x5x7 groups, every (group, local) of the 8x4x4 launch comes from exactly one invocation of the 8x4x2 launch with Z doubled, at the same global invocation
#include "../../gfx/vk_android/vka_csretile.h"
#include <stdio.h>
#include <stdlib.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    CHECK(vkrt_cs_retile(1, 1, VKRT_OOT_CS_KEY, 0, 0, 8, 9, 12, 65535), "the 9e6b grid");
    CHECK(!vkrt_cs_retile(0, 1, VKRT_OOT_CS_KEY, 0, 0, 8, 9, 12, 65535), "off");
    CHECK(!vkrt_cs_retile(1, 0, VKRT_OOT_CS_KEY, 0, 0, 8, 9, 12, 65535), "another game");
    CHECK(!vkrt_cs_retile(1, 1, 1, 0, 0, 8, 9, 12, 65535), "another shader");
    CHECK(!vkrt_cs_retile(1, 1, VKRT_OOT_CS_KEY, 1, 0, 8, 9, 12, 65535), "indirect");
    CHECK(!vkrt_cs_retile(1, 1, VKRT_OOT_CS_KEY, 0, 1, 8, 9, 12, 65535), "spilled shared memory");
    CHECK(!vkrt_cs_retile(1, 1, VKRT_OOT_CS_KEY, 0, 0, 8, 9, 40000, 65535), "doubled Z over the limit");
    CHECK(!vkrt_cs_retile(1, 1, VKRT_OOT_CS_KEY, 0, 0, 0, 9, 12, 65535), "an empty grid");
    for (uint32_t X = 1; X <= 6; X++) for (uint32_t Y = 1; Y <= 5; Y++) for (uint32_t Z = 1; Z <= 7; Z++) {
        size_t n = (size_t)X * 8 * Y * 4 * Z * 4; unsigned char *seen = calloc(n, 1); int bad = 0;
        for (uint32_t gz = 0; gz < 2 * Z; gz++) for (uint32_t gy = 0; gy < Y; gy++) for (uint32_t gx = 0; gx < X; gx++)
            for (uint32_t lz = 0; lz < 2; lz++) for (uint32_t ly = 0; ly < 4; ly++) for (uint32_t lx = 0; lx < 8; lx++) {
                uint32_t gl[3], gr[3], lo[3]; vkrt_map(gx, gy, gz, lx, ly, lz, gl, gr, lo);
                // the original launch's global invocation for that group and local
                if (gr[0] * 8 + lo[0] != gl[0] || gr[1] * 4 + lo[1] != gl[1] || gr[2] * 4 + lo[2] != gl[2] || lo[2] >= 4 || gr[2] >= Z) bad++;
                size_t i = ((size_t)gl[2] * Y * 4 + gl[1]) * X * 8 + gl[0];
                if (i >= n || seen[i]++) bad++;
            }
        for (size_t i = 0; i < n; i++) if (seen[i] != 1) bad++;
        CHECK(!bad, "grid %ux%ux%u: %d invocations differ", X, Y, Z, bad);
        free(seen);
    }
    printf("compute retile: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
