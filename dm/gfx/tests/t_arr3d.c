// EVOLVED: 273 — §13.3 (../vk_android/vka_arr3d.h): a 3D volume read as a 2D array through its shadow. Which bindings take it (sampled single-sample colour 3D images a
// binding wants as an array, the switch on), when the shadow is copied again (new, written, uploaded), the table lookup, and the copy's map: for a 16x8x6 volume every
// 2D-array fetch (u, v, layer) equals the 3D fetch (u, v, slice = layer) — what Ocarina's fog shaders expect of a texture of shape 0x9 over the volume
#include "../vk_android/vka_arr3d.h"
#include <stdio.h>
#include <stdlib.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    CHECK(vka3_wants(1, 0, 1, 1, 1, 1), "a sampled 3D colour volume wanted as an array");
    CHECK(!vka3_wants(0, 0, 1, 1, 1, 1) && !vka3_wants(1, 1, 1, 1, 1, 1) && !vka3_wants(1, 0, 0, 1, 1, 1) && !vka3_wants(1, 0, 1, 0, 1, 1) && !vka3_wants(1, 0, 1, 1, 4, 1) && !vka3_wants(1, 0, 1, 1, 1, 0),
          "off, storage, not 3D, not an array, MSAA, depth: none");
    CHECK(vka3_stale(1, 0, 0, 0, 0) && vka3_stale(0, 5, 7, 6, 7) && vka3_stale(0, 5, 7, 5, 8) && !vka3_stale(0, 5, 7, 5, 7), "copied again when new, written or uploaded; not otherwise");
    struct { uint64_t src; int x; } tab[3] = {{11, 0}, {22, 0}, {33, 0}};
    CHECK(vka3_find(&tab[0].src, sizeof tab[0], 3, 22) == 1 && vka3_find(&tab[0].src, sizeof tab[0], 3, 44) == -1, "the table by serial");
    enum { W = 16, H = 8, D = 6 }; uint32_t *vol = malloc(W * H * D * 4), *arr = malloc(W * H * D * 4); int bad = 0;
    for (int i = 0; i < W * H * D; i++) vol[i] = (uint32_t)(i * 2654435761u);
    vka3_copy(vol, W, H, D, arr);
    for (int z = 0; z < D; z++) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (arr[(z * H + y) * W + x] != vol[(z * H + y) * W + x]) bad++;
    CHECK(!bad, "every (u, v, layer) reads (u, v, slice): %d differ", bad);
    free(vol); free(arr);
    printf("3D as 2D array: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
