// EVOLVED: 286 item 1 — DM_VK_POOL_FAST's logic (dm/gfx/vk_android/vka_poolcache.h, vka_place.h). 1a: a pool finalized and made again over the same range and size
// takes the kept memory back; another size, or the same size at another address, does not (the 285 path); the reused memory's content is what the new pool wrote (the
// placement copies the guest's bytes in, modelled here as vka_mem.c place does it); the cache holds at most its cap, least recently put out first. 1b: the band of pools
// placed by 2 MiB ranges, and the range an ask places; with the switch off (cap 0 / band min 0) everything takes the 285 path
#include "../../gfx/vk_android/vka_poolcache.h"
#include "../../gfx/vk_android/vka_place.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
#define MB (1ull << 20)
static int bad;
// A model of place() / unplace() with the cache: "memory" is a malloc'd block, the guest range a byte array
static pc_cache C; static int n_alloc, n_free;
static uint8_t guest[64 * 1024];
typedef struct { uint64_t lo, n; uint8_t *mem; } seg;
static seg place_model(uint64_t lo, uint64_t n, int fast) {
    seg s = {lo, n, NULL}; pc_ent got, ev[8]; int k = fast ? pc_overlap(&C, lo, lo + n, 1, ev, 8) : 0;
    for (int i = 0; i < k; i++) { free((void *)(uintptr_t)ev[i].mem); n_free++; }
    if (fast && pc_take(&C, lo, n, 7, &got)) s.mem = (uint8_t *)(uintptr_t)got.mem;
    else { s.mem = malloc(n); memset(s.mem, 0, n); n_alloc++; }
    memcpy(s.mem, guest + lo, n);   // (place: copy_readable, the guest's bytes into the memory before it is mapped over the range)
    return s;
}
static void unplace_model(seg s, int fast) {
    memcpy(guest + s.lo, s.mem, s.n);   // (the guest's pages get the bytes back)
    pc_ent e = {s.lo, s.n, (uint64_t)(uintptr_t)s.mem, 0, 0, 7}, ev[8]; int k = fast ? pc_put(&C, &e, ev, 8) : -1;
    if (k < 0) { free(s.mem); n_free++; return; }
    for (int i = 0; i < k; i++) { free((void *)(uintptr_t)ev[i].mem); n_free++; }
}
int main(void) {
    C.cap = 16 * 1024;
    // 1a: finalize and make again, same range and size
    memset(guest + 4096, 0xAA, 4096); seg a = place_model(4096, 4096, 1); a.mem[10] = 0xBB;   // (the GPU wrote)
    unplace_model(a, 1); CHECK(C.n == 1 && C.bytes == 4096, "kept: %d entries %llu bytes", C.n, (unsigned long long)C.bytes);
    memset(guest + 4096, 0x5C, 4096);   // the game writes the new pool's content
    int al = n_alloc; seg b = place_model(4096, 4096, 1);
    CHECK(n_alloc == al && b.mem == a.mem, "same range and size: not reused (allocations %d -> %d)", al, n_alloc);
    int same = 1; for (int i = 0; i < 4096; i++) same &= b.mem[i] == 0x5C;
    CHECK(same, "the reused memory holds the old pool's bytes, not the new content");
    unplace_model(b, 1);
    // another size at the same address: not reused, and the kept entry over it goes out first
    al = n_alloc; int fr = n_free; seg c = place_model(4096, 8192, 1);
    CHECK(n_alloc == al + 1 && n_free == fr + 1 && C.n == 0, "another size: allocations +%d, frees +%d, cache %d", n_alloc - al, n_free - fr, C.n);
    unplace_model(c, 1);
    // the same size at another address: not reused (only the same range)
    al = n_alloc; seg d = place_model(32768, 8192, 1); CHECK(n_alloc == al + 1 && C.n == 1, "same size at another address reused");
    unplace_model(d, 1);
    // the cap: least recently put out first
    pc_ent ev[8]; pc_ent big = {49152, 12288, 1, 0, 0, 7}; int k = pc_put(&C, &big, ev, 8);
    CHECK(k == 2 && ev[0].lo == 4096 && C.bytes <= C.cap, "cap: %d out (first %#llx), %llu bytes", k, k ? (unsigned long long)ev[0].lo : 0ull, (unsigned long long)C.bytes);
    for (int i = 0; i < k; i++) if (ev[i].mem > 1) { free((void *)(uintptr_t)ev[i].mem); n_free++; }
    pc_ent huge = {0, 1 << 20, 2, 0, 0, 7}; CHECK(pc_put(&C, &huge, ev, 8) == -1, "an entry over the cap was kept");
    pc_ent ovl = {50000, 4096, 3, 0, 0, 7}; CHECK(pc_put(&C, &ovl, ev, 8) == -1, "an entry over another one was kept");
    k = pc_trim(&C, 0, ev, 8); CHECK(C.n == 0 && C.bytes == 0, "trim left %d", C.n);
    for (int i = 0; i < k; i++) if (ev[i].mem > 3) { free((void *)(uintptr_t)ev[i].mem); n_free++; }
    // the switch off: never kept, never reused
    pc_cache off = {.cap = 0}; pc_ent e0 = {0, 4096, 0, 0, 0, 7}; CHECK(pc_put(&off, &e0, ev, 8) == -1, "cap 0 kept an entry");
    al = n_alloc; seg f = place_model(4096, 4096, 0); unplace_model(f, 0); seg g = place_model(4096, 4096, 0); CHECK(n_alloc == al + 2, "off: reused"); unplace_model(g, 0);
    // 1b: the band and the ranges
    uint64_t pm = 1024 * MB, jc = 256 * MB, gr = 2 * MB;
    CHECK(!pc_range_band(8 * MB, 16 * MB, pm, jc, gr), "8 MiB in the band");
    CHECK(pc_range_band(16 * MB, 16 * MB, pm, jc, gr) && pc_range_band(202 * MB, 16 * MB, pm, jc, gr) && pc_range_band(256 * MB, 16 * MB, pm, jc, gr), "16 / 202 / 256 MiB not in the band");
    CHECK(!pc_range_band(300 * MB, 16 * MB, pm, jc, gr), "300 MiB (over the join cap) in the band");
    CHECK(!pc_range_band(2048 * MB, 16 * MB, pm, 4096 * MB, gr), "a pool of the 285 parts band taken");
    CHECK(!pc_range_band(202 * MB, 0, pm, jc, gr), "band min 0 (off) took a pool");
    uint64_t lo = 0, hi = 0, mem = 0x10000000;
    CHECK(vkp_part(mem, 202 * MB, mem + 5 * MB + 100, mem + 5 * MB + 300, gr, &lo, &hi) && lo == mem + 4 * MB && hi == mem + 6 * MB, "a 200-byte ask placed %#llx-%#llx", (unsigned long long)lo, (unsigned long long)hi);
    CHECK(vkp_part(mem, 202 * MB, mem + 201 * MB, mem + 202 * MB, gr, &lo, &hi) && lo == mem + 200 * MB && hi == mem + 202 * MB, "the last range %#llx-%#llx", (unsigned long long)lo, (unsigned long long)hi);
    CHECK(!vkp_part(mem, 202 * MB, mem, mem + 202 * MB, gr, &lo, &hi), "a whole-pool ask placed by a range (it is the 285 path)");
    if (bad) { fprintf(stderr, "t_android_poolfast: FAIL (%d)\n", bad); return 1; }
    printf("t_android_poolfast: ok (allocations %d, frees %d)\n", n_alloc, n_free); return 0;
}
