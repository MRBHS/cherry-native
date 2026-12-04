// EVOLVED: 287 item 7 — the slot memo (dm/gfx/vk_android/vka_slotmemo.h) on a model of the pool table: the same ID with the same view does not write its slot again;
// a new serial (another key) writes it; a write by another path clears the memo, so the next refresh writes; with the memo off every refresh does the 286 work
#include "../../gfx/vk_android/vka_slotmemo.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
static sm_tab *T; static uint64_t slot[64]; static int writes, lookups;
static void put_slot(uint32_t id, uint64_t view) { sm_clear(T, id); if (slot[id] != view) { slot[id] = view; writes++; } }   // slot_put_locked
static void refresh(int memo, uint32_t id, uint64_t key, uint64_t view) {   // slot_refresh_rec
    if (memo && sm_hit(T, id, key)) return;
    lookups++; put_slot(id, view); if (memo) sm_put(T, id, key);
}
int main(void) {
    int bad = 0; T = calloc(1, sizeof *T);
    for (int f = 0; f < 100; f++) refresh(1, 7, 0xA1, 0x1000);
    CHECK(writes == 1 && lookups == 1, "same ID and view: %d writes, %d full refreshes", writes, lookups);
    refresh(1, 7, 0xB2, 0x2000); CHECK(writes == 2 && slot[7] == 0x2000, "a new serial did not write");
    put_slot(7, 0x3000);   // another path writes the slot
    refresh(1, 7, 0xB2, 0x2000); CHECK(writes == 4 && slot[7] == 0x2000, "after another path's write the memo still skipped");
    int l0 = lookups; for (int f = 0; f < 10; f++) refresh(0, 9, 0xC3, 0x4000); CHECK(lookups == l0 + 10, "off: skipped");
    if (bad) { fprintf(stderr, "t_android_slotmemo: FAIL (%d)\n", bad); return 1; }
    printf("t_android_slotmemo: ok\n"); return 0;
}
