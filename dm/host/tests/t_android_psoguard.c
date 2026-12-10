#include <assert.h>
#include <stdio.h>
#include "../../gfx/vk_android/vka_psoguard.h"

int main(void) {
    assert(vkpg_low_memory(1023, 1024));
    assert(!vkpg_low_memory(1024, 1024) && !vkpg_low_memory(16384, 1024));
    assert(!vkpg_low_memory(0, 1024) && !vkpg_low_memory(512, 0));
    vkpb_set busy = {0}, skipped = {0};
    unsigned owners[VKPB_MAX] = {0};
    assert(vkpg_busy_begin(&busy, owners, 7));
    assert(vkpg_busy_begin(&busy, owners, 11));
    assert(!vkpg_busy_begin(&busy, owners, 11));
    assert(vkpg_busy_end(&busy, owners, 7));
    assert(!vkpg_busy_end(&busy, owners, 11));
    assert(vkpb_carry(&skipped, &busy) == 1 && vkpb_has(&skipped, 11) && !vkpb_has(&skipped, 7));
    assert(vkpg_busy_end(&busy, owners, 11) && !busy.n);
    puts("t_android_psoguard: OK");
}
