// EVOLVED: 285 item 3 — the GPU's clock put on the host's (vka_exec.c, the M2 / M4 measurements). Every host mark of those measurements (the wait's return, post_run,
// g_done, the game woken, the M4 ring) is now_ns(): CLOCK_MONOTONIC on Android (hle_os.c now_ns -> plat_android.c plat_abs_time). The calibration pair is taken in
// one vkGetCalibratedTimestamps call (DEVICE with a host domain the device lists): CLOCK_MONOTONIC as is, CLOCK_MONOTONIC_RAW moved onto CLOCK_MONOTONIC by the two
// clocks read side by side. 284-fix1 paired the DEVICE value with now_ns() read around the call instead. A converted end is then checked against a later host mark
// of the same work (its completion processed): negative by more than 1 ms or later by more than 1 s is an error, counted and shown, and a window whose conversions
// are mostly errors drops the calibrated pair for the completions' offset. Free of Vulkan: dm/host/tests/t_android_gpuclock.c checks it
#pragma once
#include <stdint.h>

enum { GCLK_DOM_NONE, GCLK_DOM_MONO, GCLK_DOM_RAW, GCLK_DOM_OWN };   // OWN: no host domain from the device: now_ns() read around the DEVICE read (284-fix1)
static const char *const gclk_dom_name[4] = {"none", "CLOCK_MONOTONIC", "CLOCK_MONOTONIC_RAW (moved onto CLOCK_MONOTONIC)", "CLOCK_MONOTONIC around the call"};
enum { GCLK_OK, GCLK_NEG, GCLK_FAR };

// host_ns = tick * tick_ns + off
static inline double gclk_off(uint64_t tick, uint64_t host_ns, double tick_ns) { return (double)host_ns - (double)tick * tick_ns; }
static inline uint64_t gclk_host(uint64_t tick, double tick_ns, double off) { double v = (double)tick * tick_ns + off; return v > 0 ? (uint64_t)v : 0; }
// a CLOCK_MONOTONIC_RAW value on CLOCK_MONOTONIC, by a pair of the two clocks read together (raw_ref, mono_ref)
static inline uint64_t gclk_raw_to_mono(uint64_t raw, uint64_t raw_ref, uint64_t mono_ref) { return (uint64_t)((int64_t)raw + ((int64_t)mono_ref - (int64_t)raw_ref)); }
// the converted GPU end against a host mark that comes after it (the completion processed, the wait's return)
static inline int gclk_check(uint64_t gpu_host, uint64_t mark) {
    int64_t d = (int64_t)mark - (int64_t)gpu_host;
    return d < -1000000ll ? GCLK_NEG : d > 1000000000ll ? GCLK_FAR : GCLK_OK;
}
