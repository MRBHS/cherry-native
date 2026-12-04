// EVOLVED: 273 — the present's hold on the submission queue's lock. The copy into the swapchain image is a submission on the replay's queue (its lock V.qmu, as every
// submission); vkQueuePresentKHR on that queue needs the lock too (external synchronisation), and on Qualcomm's driver it blocked 16 ms a frame there ("the lock held
// by the present 16.1"): the next frame's vkQueueSubmit waited behind it. With a queue of its own for the present (a second queue of the same family, vka_dev.c
// V.qp; Longshot's rule that a present waits on the queue it is made on, reimplemented), the lock is let go right after the copy's submission and the present runs on
// its queue under its own lock. One present thread keeps the order. Without a second queue it stays as before. Free of Vulkan: t_android_presentq.c checks it.
#pragma once
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef struct { uint32_t us[600]; int n; } vkpq_stat;   // the lock's hold a present, in µs, over a window
static inline uint64_t vkpq_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec; }
static int vkpq_cmp(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return x < y ? -1 : x > y; }
// "present lock: held p50/p95 X/Y ms (N presents, own queue|the replay's queue)" once the window is full, else b[0] = 0
static inline void vkpq_note(vkpq_stat *s, uint64_t held_ns, int own, char *b, size_t n) {
    b[0] = 0;
    s->us[s->n++] = held_ns / 1000 > UINT32_MAX ? UINT32_MAX : (uint32_t)(held_ns / 1000);
    if (s->n < (int)(sizeof s->us / sizeof *s->us)) return;
    qsort(s->us, (size_t)s->n, sizeof *s->us, vkpq_cmp);
    snprintf(b, n, "present lock: held p50/p95 %.2f/%.2f ms (%d presents, %s)", s->us[s->n / 2] / 1000.0, s->us[s->n * 95 / 100] / 1000.0, s->n, own ? "the present on a queue of its own" : "the present on the replay's queue");
    s->n = 0;
}
// After the copy's submission, with qmu held since locked_at: the present on its own queue (pmu its lock) once qmu is let go, or on the shared queue before. Returns
// the present's result; *held the time qmu was held
static inline int vkpq_present(pthread_mutex_t *qmu, pthread_mutex_t *pmu, int own, uint64_t locked_at, int (*present)(void *), void *ctx, uint64_t *held) {
    int pr;
    if (own) { *held = vkpq_now() - locked_at; pthread_mutex_unlock(qmu); pthread_mutex_lock(pmu); pr = present(ctx); pthread_mutex_unlock(pmu); }
    else { pr = present(ctx); *held = vkpq_now() - locked_at; pthread_mutex_unlock(qmu); }
    return pr;
}
