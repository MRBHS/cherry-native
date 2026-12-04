// EVOLVED: 282 item 5 — occlusion Precisa with the previous frame's result (DM_VK_OCC_LATENCY=1): per report address, the last count the GPU gave. The replay writes
// that count into the report's record as soon as it meets the report (1 the first time: visible), and the completion thread puts the new count here, not in the record,
// so neither the CPU nor the GPU waits for the current frame's query. One writer (the completion thread) and one reader (the replay thread): each entry's value is
// stored before its address. Free of Vulkan: dm/host/tests/t_android_occlat.c checks it
#pragma once
#include <stdint.h>
#include <stdatomic.h>

#define VKOL_N 8192
typedef struct { _Atomic uint64_t addr, val; } vkol_ent;
typedef struct { vkol_ent e[VKOL_N]; } vkol;

static inline uint32_t vkol_h(uint64_t a) { a ^= a >> 33; a *= 0xff51afd7ed558ccdull; a ^= a >> 33; return (uint32_t)a; }
// The completion thread: the count the GPU gave for the report at addr
static inline void vkol_put(vkol *t, uint64_t addr, uint64_t count) {
    uint32_t h = vkol_h(addr);
    for (uint32_t i = 0; i < 16; i++) {
        vkol_ent *e = &t->e[(h + i) & (VKOL_N - 1)]; uint64_t a = atomic_load_explicit(&e->addr, memory_order_acquire);
        if (a == addr || !a) { atomic_store_explicit(&e->val, count, memory_order_relaxed); atomic_store_explicit(&e->addr, addr, memory_order_release); return; }
    }
    vkol_ent *e = &t->e[h & (VKOL_N - 1)];   // (a full run: the home slot is taken over)
    atomic_store_explicit(&e->addr, 0, memory_order_release); atomic_store_explicit(&e->val, count, memory_order_relaxed); atomic_store_explicit(&e->addr, addr, memory_order_release);
}
// The replay: the last count for addr, or 1 (visible) when it has none yet; *had says which
static inline uint64_t vkol_get(const vkol *t, uint64_t addr, int *had) {
    uint32_t h = vkol_h(addr);
    for (uint32_t i = 0; i < 16; i++) {
        const vkol_ent *e = &t->e[(h + i) & (VKOL_N - 1)]; uint64_t a = atomic_load_explicit(&e->addr, memory_order_acquire);
        if (a == addr) { *had = 1; return atomic_load_explicit(&e->val, memory_order_relaxed); }
        if (!a) break;
    }
    *had = 0; return 1;
}
