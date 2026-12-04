// EVOLVED: 273 — the present off the submission queue's lock (vka_presentq.h): a simulated driver whose present blocks 16 ms; the replay's next submission must not
// wait more than 1 ms for the lock with a present queue of its own, and does wait about 16 ms with the present on the shared queue (the 272 behaviour). The present
// order is kept and the "present lock:" line comes out with the window's p50 / p95
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "../../gfx/vk_android/vka_presentq.h"

static pthread_mutex_t qmu = PTHREAD_MUTEX_INITIALIZER, pmu = PTHREAD_MUTEX_INITIALIZER;
static volatile int presenting, order[8], norder;
static int slow_present(void *ctx) { presenting = 1; usleep(16000); order[norder++] = (int)(intptr_t)ctx; presenting = 0; return 0; }
typedef struct { int own; int frame; } job;
static void *present_thread(void *a) {
    job *j = a;
    pthread_mutex_lock(&qmu); uint64_t t0 = vkpq_now(); usleep(200);   // the copy's submission under the lock
    uint64_t held; vkpq_present(&qmu, &pmu, j->own, t0, slow_present, (void *)(intptr_t)j->frame, &held);
    return NULL;
}
static uint64_t submit_wait(int own, int frame) {   // the replay submits while the present is in the driver: how long it waits for the lock
    job j = {own, frame}; pthread_t th; pthread_create(&th, NULL, present_thread, &j);
    while (!presenting) usleep(50);
    uint64_t t0 = vkpq_now(); pthread_mutex_lock(&qmu); uint64_t w = vkpq_now() - t0; pthread_mutex_unlock(&qmu);
    pthread_join(th, NULL);
    return w;
}
int main(void) {
    uint64_t own = submit_wait(1, 1), shared = submit_wait(0, 2);
    printf("next submission waited %.2f ms with a present queue, %.2f ms on the shared queue\n", own / 1e6, shared / 1e6);
    assert(own <= 1000000ull);        // at most 1 ms
    assert(shared >= 10000000ull);    // the old way: behind the 16 ms present
    for (int f = 3; f < 8; f++) submit_wait(1, f);
    for (int i = 0; i < norder; i++) assert(order[i] == i + 1);   // presented in order
    vkpq_stat st = {0}; char line[160] = "";
    for (int i = 0; i < 600; i++) vkpq_note(&st, (uint64_t)(i < 570 ? 300000 : 16000000), 1, line, sizeof line);
    assert(strstr(line, "present lock: held p50/p95 0.30/16.00 ms (600 presents, the present on a queue of its own)"));
    printf("t_android_presentq: the next submission not behind a 16 ms present, order kept, %s: ok\n", line);
    return 0;
}
