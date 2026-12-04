// DEF-B M3: the swapchain create infos tried after a refusal (dm/gfx/vk_android/vka_swapfb.h): no pre-rotation first, then the surface's other formats, the inherited
// alpha and the minimum image count; no try twice, at most SWFB_MAX
#include <stdio.h>
#include "../../gfx/vk_android/vka_swapfb.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    swfb_try t[SWFB_MAX];
    // PanVK on the X8 Pro (zeldamali): pre-rotated 90 (0x2), format 37 refused; the surface offers identity and rotations, formats 37 and 44, opaque and inherit alpha
    uint32_t f[] = {44};
    int n = swfb_plan(t, SWFB_MAX, 0x2, 0x1 | 0x2 | 0x4 | 0x8, f, 1, 0x1 | 0x8, 2, 3);
    CHECK(n >= 5, "tries: %d", n);
    CHECK(t[0].transform == 0x1 && t[0].format == 0 && t[0].alpha == 0x1 && t[0].images == 3, "first: no pre-rotation, as asked otherwise");
    int fmt = 0, inh = 0, few = 0;
    for (int i = 0; i < n; i++) { fmt |= t[i].format == 44; inh |= t[i].alpha == 0x8; few |= t[i].images == 2;
        for (int j = 0; j < i; j++) CHECK(!(t[i].transform == t[j].transform && t[i].format == t[j].format && t[i].alpha == t[j].alpha && t[i].images == t[j].images), "try %d repeats %d", i, j); }
    CHECK(fmt && inh && few, "another format, the inherited alpha and the minimum count are all tried");
    // no identity transform on offer: the refused transform stays, the other changes are still tried
    n = swfb_plan(t, SWFB_MAX, 0x2, 0x2, f, 1, 0x1, 2, 3);
    CHECK(n >= 2 && t[0].transform == 0x2, "no identity: %d tries, first transform %#x", n, t[0].transform);
    // many formats: capped
    uint32_t many[40]; for (int i = 0; i < 40; i++) many[i] = 100u + (uint32_t)i;
    n = swfb_plan(t, SWFB_MAX, 0x2, 0x3, many, 40, 0x9, 2, 3);
    CHECK(n == SWFB_MAX, "capped at %d: %d", SWFB_MAX, n);
    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
