// EVOLVED: 288 part B — frame pacing (vka_present.c and the game's acquire in hle_nvn.c, DM_VK_PACING), free of Vulkan for the host test t_android_pacing.
// 287's pacing (a desired time of now + the measured delay, rounded up to the grid) fed on itself: a late frame raised the delay, which made the next late; Performance
// sat at 29.8 FPS with 150 of 151 frames held two refreshes. It is gone. Now:
// B1. At most one frame waits for the panel: the game's acquire (its frame start, before it reads the controller) waits while a frame that is ready (handed to the
//     swapchain) has not reached the screen yet, at most until the vsync that shows it (pb_gate_until). The CPU and the GPU still overlap (a frame being drawn is not
//     "ready"), so the rate holds; frames do not pile up in the swapchain, so the controller is read as late as possible (the idea of low-latency modes on PCs).
//     A ready frame's time on screen is predicted from the vsync grid (anchored at a displayed time when VK_GOOGLE_display_timing gives one, else at the first present):
//     the next vsync at or after its present that is after the frame before's (pb_shown)
// B2. With display timing: a desired present time of max(now, the last one + 1 refresh) (pb_want): never two images in one refresh (no burst after a late frame), and
//     a ready frame is never held past the next free vsync. No measured delay, no rounding up
// B3. Off by itself for the run when a window's FPS is over 10 % under the cap and more than one frame waited on average (pb_guard)
#pragma once
#include <stdint.h>
typedef struct { uint64_t refresh, anchor, last_shown, last_want; } pb_state;
static inline uint64_t pb_grid(const pb_state *s, uint64_t t) {   // the first vsync at or after t
    uint64_t r = s->refresh; if (!r || !s->anchor) return t;
    if (t <= s->anchor) return s->anchor;
    return s->anchor + (t - s->anchor + r - 1) / r * r;
}
static inline uint64_t pb_shown(pb_state *s, uint64_t present_at) {   // predicted time on screen of a frame handed to the swapchain at present_at (FIFO)
    if (!s->anchor) s->anchor = present_at;
    uint64_t t = pb_grid(s, present_at); if (s->last_shown && t < s->last_shown + s->refresh) t = s->last_shown + s->refresh;
    s->last_shown = t; return t;
}
static inline uint64_t pb_want(pb_state *s, uint64_t now) {   // B2: anti-burst only
    uint64_t w = now; if (s->last_want && w < s->last_want + s->refresh) w = s->last_want + s->refresh;
    s->last_want = w; return w;
}
// B1: until when the game's frame start waits (0 = no wait): the new frame's display slot is the last frame's predicted screen time plus the hold (one refresh, or the
// cap's period when it is longer); the frame starts no earlier than that slot less its lead (its usual time from start to present, an average the caller keeps) and a
// margin of one refresh, so it becomes ready about when its slot comes and does not wait in the swapchain. The CPU and the GPU keep overlapping: a frame drawn while
// the one before waits is not held back by it
static inline uint64_t pb_gate_until(uint64_t now, uint64_t last_shown, uint64_t hold, uint64_t lead, uint64_t refresh) {
    if (!last_shown) return 0;
    uint64_t slot = last_shown + hold, early = lead + refresh;
    return slot > early && slot - early > now ? slot - early : 0;
}
static inline uint64_t pb_lead(uint64_t lead, uint64_t start, uint64_t present) { uint64_t d = present > start ? present - start : 0; return lead ? lead - lead / 4 + d / 4 : d; }   // (the average: 1/4 a frame)
// B3: 1 = turn pacing off for the run
static inline int pb_guard(double fps, double cap, double mean_ready) { return cap > 0 && fps < 0.9 * cap && mean_ready > 1.0; }

// EVOLVED: 289 parts A and B — the 30 FPS caps (a hold of 2 refreshes or more); a hold of one refresh (60) takes the 288 functions above unchanged (pb_gate).
// A. DM_VK_PACE30_REANCHOR (default 1): 286 asked each image at the last asked time + the period (a fixed grid); after a late frame the next one, still on the old
//    grid, went out ~17 ms after it (a 50 ms then 17 ms pair). Now, when the last image was shown after the time asked, the next is asked at its actual time + the
//    period, up to the vsync grid, and never earlier than that (pc30_want)
static inline uint64_t pc30_want(uint64_t last_want, uint64_t now, uint64_t period, int reanchor, uint64_t act, uint64_t act_asked, const pb_state *s) {
    uint64_t want = last_want ? last_want + period : now;   // (286 / 288)
    if (reanchor && act && act_asked && act > act_asked + s->refresh / 2) {   // the last image was shown late: the grid moves to it
        uint64_t w = pb_grid(s, act + period); if (w < act + period) w = act + period;
        if (w > want) want = w;
    }
    if (reanchor && act && want < act + period) want = act + period;   // (never less than a whole period after the last one shown)
    return want;
}
// EVOLVED: 290 item 3 — the shown time (above) comes 2-3 frames late; the previous image's own handover to the present is known at once. When it was handed over
// after the time asked for it, the next is asked at least at that handover rounded up to the vsync grid + the period (only for a hold over 1.5 refreshes: the caller)
static inline uint64_t pc30_sub(uint64_t want, uint64_t prev_sub, uint64_t prev_asked, uint64_t period, const pb_state *s) {
    if (!prev_sub || !prev_asked || prev_sub <= prev_asked) return want;
    uint64_t g = pb_grid(s, prev_sub); if (g < prev_sub && s->refresh) g += s->refresh;
    return g + period > want ? g + period : want;
}
// B. DM_VK_PACE30_SLACK_MS (default 4): the frame start waits until the slot less the p90 of its lead (start -> present, the window before) and the slack (ms) instead
//    of less the average lead and a whole refresh; the slack rises 2 ms after a window with a missed slot (up to 8 ms since 290) and falls 1 ms every window without one (290; was every 2)
//    (down to the switch's value). With a hold of one refresh, or the switch at 0, the 288 rule (pb_gate_until)
static inline uint64_t pb_gate(uint64_t now, uint64_t last_shown, uint64_t hold, uint64_t lead, uint64_t lead_p90, uint64_t refresh, uint64_t slack_ns) {
    if (hold < 2 * refresh || !slack_ns || !lead_p90) return pb_gate_until(now, last_shown, hold, lead, refresh);   // (60: exactly 288)
    if (!last_shown) return 0;
    uint64_t slot = last_shown + hold, early = lead_p90 + slack_ns;
    return slot > early && slot - early > now ? slot - early : 0;
}
// BUILD-A item 1 — DM_VK_PACE30_RESERVE (live; default 1 at the 30 caps): with the GPU's p90 over the period, an empty queue turned every GPU spike into a 50 ms
// frame and a 17 ms one after it (RELATORIO_TOOMUCH §1: ready frames mean 0.03-0.14, GPU p90 29-43 ms on the RedMagic 12 Pro). The gate then lets one frame be ready
// ahead: its slot moves one period earlier, so one frame waits in the swapchain and absorbs the spike (latency +1 period, not the 98 ms of an unbounded queue)
static inline uint64_t pb_hold_reserve(uint64_t hold, uint64_t period, uint64_t refresh, double gpu_p90_ms, int on) {
    if (!on || hold < 2 * refresh || gpu_p90_ms * 1e6 <= (double)period) return hold;
    return hold > period ? hold - period : 0;
}
static inline uint64_t pb_slack_step(uint64_t slack, uint64_t base, uint64_t refresh, int missed, int *calm) {
    (void)refresh;   // EVOLVED: 290 item 4 — cap 8 ms (was a refresh) and down 1 ms every calm window (was every 2)
    if (missed) { *calm = 0; slack += 2000000ull; return slack > 8000000ull ? 8000000ull : slack; }
    *calm = 0; if (slack > base) slack -= 1000000ull; if (slack < base) slack = base;
    return slack;
}
