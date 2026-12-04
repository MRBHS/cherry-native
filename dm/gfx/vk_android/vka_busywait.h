// EVOLVED: 282 item 1 — a busy wait for GPU work (DM_VK_BUSY_WAIT): the waiting thread polls (a fence's status, the timeline's counter, the completion counter) with a
// yield between polls instead of sleeping, so the CPU governor does not read the replay's wait for the GPU as idle time and lower its clock (281: vk-replay slept ~15 ms
// a frame on a command buffer slot when Fidelity 30's GPU passed 33.3 ms, and the prime core fell to 1.4-2.4 GHz). No nanosleep, no futex, no blocking Vulkan wait: after
// VKBW_LIMIT_NS of spinning the caller goes back to its blocking wait. Free of Vulkan and of the clock: dm/host/tests/t_android_busywait.c runs it with a simulated one
#pragma once
#include <stdint.h>
#include <sched.h>

#define VKBW_LIMIT_NS 50000000ull   // 50 ms of continuous spinning, then the blocking wait
enum { VKBW_SLOT, VKBW_FENCE, VKBW_FLOW, VKBW_PRESENT, VKBW_NSITE };

static inline void vkbw_relax(unsigned i) {
#if defined(__aarch64__)
    __asm__ volatile("yield");
#endif
    if ((i & 63) == 63) sched_yield();   // (not a sleep: the thread stays runnable)
}
// Spins until ready(arg) or limit_ns pass on clock(); 1 = ready (no blocking wait needed), 0 = the limit passed (the caller blocks). *spun gets the ns spent
static inline int vkbw_spin(int (*ready)(void *), void *arg, uint64_t (*clock)(void), uint64_t limit_ns, uint64_t *spun) {
    uint64_t t0 = clock(), t = t0;
    for (unsigned i = 0;; i++) {
        if (ready(arg)) { *spun = clock() - t0; return 1; }
        t = clock();
        if (t - t0 >= limit_ns) { *spun = t - t0; return 0; }
        vkbw_relax(i);
    }
}
// The automatic mode's decision (DM_VK_BUSY_WAIT=1): on when the GPU p50 of the last 60 frames is above the cap's period less 1 ms, or the replay core runs under
// 2,500 MHz with a late frame; off again once the GPU stayed below the period less 3 ms for 120 frames
typedef struct { int on, below; } vkbw_auto;
static inline int vkbw_auto_step(vkbw_auto *a, double gpu_p50_ms, double period_ms, unsigned core_mhz, int late) {
    if (gpu_p50_ms > period_ms - 1.0 || (core_mhz && core_mhz < 2500 && late)) { a->on = 1; a->below = 0; }
    else if (a->on) { if (gpu_p50_ms < period_ms - 3.0) { if (++a->below >= 120) { a->on = 0; a->below = 0; } } else a->below = 0; }
    return a->on;
}
