// EVOLVED: 285 item 1 — the value the per-thread ADPF session (vka_perf.c tadpf_frame) reports at each present. Never nothing: this frame's recording time when the
// worker published a new one (above 0), else the last pace window's recording ms a frame (283's vka_rec_ms_now), else the session's target. Free of the NDK:
// dm/host/tests/t_android_tadpf.c checks it
#pragma once
#include <stdint.h>

enum { TADPF_SRC_FRAME, TADPF_SRC_WINDOW, TADPF_SRC_TARGET, TADPF_SRC_PERIOD, TADPF_SRC_N };
static const char *const tadpf_src_name[TADPF_SRC_N] = {"frame", "window", "target", "period"};

// frame_ns / seq: the worker's last frame recording and its sequence (vka_worker_frame_rec_ns); *seq0: the sequence last reported as a frame value
static inline int64_t tadpf_pick(uint64_t frame_ns, uint64_t seq, uint64_t *seq0, double window_ms, int64_t target_ns, int *src) {
    if (frame_ns > 0 && seq != *seq0) { *seq0 = seq; *src = TADPF_SRC_FRAME; return (int64_t)frame_ns; }
    if (window_ms > 0) { *src = TADPF_SRC_WINDOW; return (int64_t)(window_ms * 1e6); }
    *src = TADPF_SRC_TARGET; return target_ns > 0 ? target_ns : 16666667;
}
// EVOLVED: 289 part C — Fidelity 30 (DM_VK_FID30_ADPF=1): the session's target is the cap's whole period and each report is vk-replay's whole frame, start to start (its
// GPU waits and busy-wait spin included), so the platform sees the time the frame really takes. 0 when there is no previous start or the gap is over 4 periods (a
// load or pause: the caller falls back to tadpf_pick)
static inline int64_t tadpf_period(uint64_t *prev, uint64_t now, int64_t period_ns) {
    uint64_t p = *prev; *prev = now;
    if (!p || now <= p || period_ns <= 0 || now - p > (uint64_t)period_ns * 4) return 0;
    return (int64_t)(now - p);
}
// The Fidelity guard, once a pace window: in a gameplay window (recording over 5 ms a frame and GPU p50 over 5 ms) the replay core under 3 GHz counts; two such windows
// in a row return 1 (the caller turns the session's reports off for the run with a [RED] line). A gameplay window at 3 GHz or more resets the count; others leave it
static inline int tadpf_fid_guard(int *low, unsigned core_mhz, double rec_ms, double gpu_p50_ms) {
    if (!(rec_ms > 5.0 && gpu_p50_ms > 5.0) || !core_mhz) return 0;
    if (core_mhz < 3000) return ++*low >= 2;
    *low = 0; return 0;
}
