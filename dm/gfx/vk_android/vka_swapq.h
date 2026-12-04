// EVOLVED: 286 item 3 — the swapchain image count asked for (vka_present.c), free of Vulkan for the host test t_android_swapq. env: DM_VK_SWAP_IMAGES (NULL / "" not
// set); preset: DM_VK_PRESET. 3 on the 30 FPS presets (fid30, low30) unless the env says otherwise; 0 (env "0", or no preset rule) asks the 285 count (n285). The count is
// never under the surface's minImageCount, over its maxImageCount (0: none) or over cap (the arrays' length). *src: "env", "preset" or "285"
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
static inline uint32_t swq_pick(const char *env, const char *preset, uint32_t n285, uint32_t mn, uint32_t mx, uint32_t cap, int *want, const char **src) {
    int q = 0; *src = "285";
    if (env && *env) { q = atoi(env); *src = "env"; }
    else if (preset && (!strcmp(preset, "fid30") || !strcmp(preset, "low30"))) { q = 3; *src = "preset"; }
    *want = q;
    if (q <= 0) return n285;
    uint32_t n = (uint32_t)q;
    if (n < mn) n = mn;
    if (mx && n > mx) n = mx;
    if (n > cap) n = cap;
    return n;
}
