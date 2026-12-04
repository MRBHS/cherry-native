// DEF-B M1: a sparse residency image only with two levels or more bound tile by tile, counted from its base and cut at the driver's mip tail (dm/gfx/vk_android/vka_sparse_rule.h)
#include <stdio.h>
#include "../../gfx/vk_android/vka_sparse_rule.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    // Mario Kart World, Adreno 891.14 (mariokart891driver): serial 31568 from level 3, 9 levels, NVN tiled 4 from there, the driver's mip tail from level 1: 1 level by tile
    CHECK(vks_rule_tiled(4, 1, 9) == 1 && !vks_rule_worth(vks_rule_tiled(4, 1, 9)), "the driver's mip tail leaves one tiled level: dense");
    // the A5 case: NVN tiled levels end at the base (1 or 0 left)
    CHECK(!vks_rule_worth(vks_rule_tiled(1, 9, 9)) && !vks_rule_worth(vks_rule_tiled(0, 9, 9)) && !vks_rule_worth(vks_rule_tiled(-2, 9, 9)), "NVN's mip tail alone: dense");
    // a base-0 image that tiles: kept (serial 33879 8192x8192 levels 5, 5 levels by tile; serial 31488 6144x6144, 4 levels by tile)
    CHECK(vks_rule_tiled(5, 5, 5) == 5 && vks_rule_worth(5), "five tiled levels: residency");
    CHECK(vks_rule_tiled(4, 4, 4) == 4 && vks_rule_worth(4), "four tiled levels: residency");
    // res_candidate's form (no driver count yet)
    CHECK(vks_rule_worth(vks_rule_tiled(2, UINT32_MAX, UINT32_MAX)) && !vks_rule_worth(vks_rule_tiled(1, UINT32_MAX, UINT32_MAX)), "res_candidate: two NVN tiled levels or more");
    // the driver reports no mip tail (mtfl past levels): NVN's count
    CHECK(vks_rule_tiled(3, 20, 6) == 3, "no driver mip tail: NVN's count");
    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
