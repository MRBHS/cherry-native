// EVOLVED: 285 item 3 — the GPU clock on the host's (dm/gfx/vk_android/vka_gpuclock.h): a synthetic GPU timestamp converted by a calibration pair lands within 1 ms of the
// host time expected, from a CLOCK_MONOTONIC pair and from a CLOCK_MONOTONIC_RAW one 3.65 s apart (284's constant "GPU end -> wait return"); a pair from another domain
// used as is gives errors, which are counted
#include "../../gfx/vk_android/vka_gpuclock.h"
#include <stdio.h>

#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)

int main(void) {
    int bad = 0; const double tick_ns = 52.083333; const uint64_t base_tick = 123456789012ull, mono0 = 5000000000000ull, raw_minus_mono = 3650000000ull;
    // the GPU's tick T is at host time mono0 + (T - base_tick) * tick_ns on CLOCK_MONOTONIC
    double off = gclk_off(base_tick, mono0, tick_ns);
    int ok = 0, err = 0;
    for (int i = 0; i < 1000; i++) {
        uint64_t t = base_tick + (uint64_t)i * 320000ull, want = mono0 + (uint64_t)((double)(t - base_tick) * tick_ns);
        uint64_t got = gclk_host(t, tick_ns, off); int64_t d = (int64_t)got - (int64_t)want; if (d < 0) d = -d;
        if (d < 1000000) ok++;
        if (gclk_check(got, want + 200000) != GCLK_OK) err++;
    }
    CHECK(ok == 1000 && err == 0, "CLOCK_MONOTONIC pair: %d of 1000 within 1 ms, %d errors", ok, err);
    // the same pair taken on CLOCK_MONOTONIC_RAW (3.65 s ahead): moved onto CLOCK_MONOTONIC first
    uint64_t raw_pair = mono0 + raw_minus_mono, mono_host = gclk_raw_to_mono(raw_pair, 777000000000ull + raw_minus_mono, 777000000000ull);
    double off2 = gclk_off(base_tick, mono_host, tick_ns); ok = 0; err = 0;
    for (int i = 0; i < 1000; i++) {
        uint64_t t = base_tick + (uint64_t)i * 320000ull, want = mono0 + (uint64_t)((double)(t - base_tick) * tick_ns), got = gclk_host(t, tick_ns, off2);
        int64_t d = (int64_t)got - (int64_t)want; if (d < 0) d = -d; if (d < 1000000) ok++;
        if (gclk_check(got, want + 200000) != GCLK_OK) err++;
    }
    CHECK(ok == 1000 && err == 0, "CLOCK_MONOTONIC_RAW pair moved: %d of 1000 within 1 ms, %d errors", ok, err);
    // the raw pair used as is (284-fix1's case): every conversion is 3.65 s late, and each is counted as an error (negative: after the mark that follows it)
    double off3 = gclk_off(base_tick, raw_pair, tick_ns); int neg = 0, far = 0;
    for (int i = 0; i < 100; i++) { uint64_t t = base_tick + (uint64_t)i * 320000ull, want = mono0 + (uint64_t)((double)(t - base_tick) * tick_ns); int k = gclk_check(gclk_host(t, tick_ns, off3), want + 200000); neg += k == GCLK_NEG; far += k == GCLK_FAR; }
    CHECK(neg == 100, "a pair from another domain: %d of 100 counted negative", neg);
    // a pair 3.65 s behind: counted as over 1 s
    double off4 = gclk_off(base_tick, mono0 - raw_minus_mono, tick_ns); far = 0;
    for (int i = 0; i < 100; i++) { uint64_t t = base_tick + (uint64_t)i * 320000ull, want = mono0 + (uint64_t)((double)(t - base_tick) * tick_ns); far += gclk_check(gclk_host(t, tick_ns, off4), want + 200000) == GCLK_FAR; }
    CHECK(far == 100, "a pair 3.65 s behind: %d of 100 counted over 1 s", far);
    if (bad) { fprintf(stderr, "t_android_gpuclock: FAIL (%d)\n", bad); return 1; }
    printf("t_android_gpuclock: ok\n"); return 0;
}
