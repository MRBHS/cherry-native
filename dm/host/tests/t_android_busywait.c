// EVOLVED: 282 item 1 — the busy wait (dm/gfx/vk_android/vka_busywait.h): with a simulated fence that is ready after N polls the wait ends without sleeping (no
// blocking call is made: the poll and the clock are the only things it calls); after 50 simulated ms it gives up so the caller blocks; the automatic mode turns on and off
#include "../../gfx/vk_android/vka_busywait.h"
#include <stdio.h>

static uint64_t g_t; static int g_polls, g_ready_at;
static uint64_t sim_clock(void) { g_t += 1000; return g_t; }   // 1 us a read
static int sim_ready(void *a) { (void)a; return ++g_polls >= g_ready_at; }
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)

int main(void) {
    int bad = 0; uint64_t spun = 0;
    g_t = 0; g_polls = 0; g_ready_at = 500;
    CHECK(vkbw_spin(sim_ready, NULL, sim_clock, VKBW_LIMIT_NS, &spun) == 1 && g_polls == 500 && spun < VKBW_LIMIT_NS, "ready after 500 polls: done spinning (%d polls, %llu ns)", g_polls, (unsigned long long)spun);
    g_t = 0; g_polls = 0; g_ready_at = 1 << 30;
    CHECK(vkbw_spin(sim_ready, NULL, sim_clock, VKBW_LIMIT_NS, &spun) == 0 && spun >= VKBW_LIMIT_NS, "never ready: back to the blocking wait after 50 ms (%llu ns)", (unsigned long long)spun);
    vkbw_auto a = {0};
    CHECK(!vkbw_auto_step(&a, 20.0, 33.3, 4000, 0), "GPU well under the period: off");
    CHECK(vkbw_auto_step(&a, 35.0, 33.3, 4000, 1), "GPU over the period less 1 ms: on");
    int k = 0; while (k < 200 && vkbw_auto_step(&a, 25.0, 33.3, 4000, 0)) k++;
    CHECK(k == 119, "off after 120 frames below the period less 3 ms (%d)", k);
    CHECK(vkbw_auto_step(&a, 20.0, 33.3, 1400, 1), "a slow replay core with a late frame: on");
    if (bad) { fprintf(stderr, "t_android_busywait: FAIL (%d)\n", bad); return 1; }
    printf("t_android_busywait: ok\n"); return 0;
}
