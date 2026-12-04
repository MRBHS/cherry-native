// EVOLVED: 272 — the per-pipeline VRS table and exclusion list of Ocarina of Time (dm/gfx/vk_android/vka_vrs_hot.h, DM_VK_OOT_HOTPASS_VRS / DM_VK_VRS_EXCLUDE_FS)
#include <assert.h>
#include <stdio.h>
#include "../../gfx/vk_android/vka_vrs_hot.h"

int main(void) {
    // off: nothing; 2x1 (1): the scene table only; 2x2 (2): the HDR table too, and only on the HDR scene target
    assert(!vka_vrs_hot(0x1e4d2630d24846d0ull, 0, 1));
    assert(vka_vrs_hot(0x1e4d2630d24846d0ull, 1, 0) && vka_vrs_hot(0x1e4d2630d24846d0ull, 2, 0));
    assert(!vka_vrs_hot(0x8b13ac32679a0a3eull, 1, 1));
    assert(!vka_vrs_hot(0x8b13ac32679a0a3eull, 2, 0) && vka_vrs_hot(0x8b13ac32679a0a3eull, 2, 1));
    assert(!vka_vrs_hot(0x1234ull, 2, 1) && !vka_vrs_hot(0, 2, 1));
    // the exclusion list: hex with or without 0x, ',' ';' or spaces between, a malformed entry skipped
    assert(vka_vrs_excluded("1e4d2630d24846d0", 0x1e4d2630d24846d0ull));
    assert(vka_vrs_excluded(" zz9, 0x5AD65C0EEFD09C7F ;", 0x5ad65c0eefd09c7full));
    assert(!vka_vrs_excluded("1e4d2630d24846d0", 0x5ad65c0eefd09c7full));
    assert(!vka_vrs_excluded("", 1) && !vka_vrs_excluded(NULL, 1) && !vka_vrs_excluded(";;, ", 0));
    printf("t_android_vrs_hot: 12 scene keys, 5 HDR keys at 2x2 only, exclusion list: ok\n");
    return 0;
}
