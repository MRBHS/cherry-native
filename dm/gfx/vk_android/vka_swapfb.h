// DEF-B M3: the swapchain create infos tried after the first is refused (vka_present.c swap_create). PanVK (Mesa 26.3.0 panvk.8, Mali-G720, log zeldamali) refused
// every vkCreateSwapchainKHR 1268x2756 format 37 (R8G8B8A8_UNORM) pre-rotated 90 degrees with VK_ERROR_INVALID_EXTERNAL_HANDLE (-1000072003, 7,216 times): Android's
// swapchain (libvulkan) allocates the gralloc buffers and the driver imports each (VkNativeBufferANDROID), and the import is what failed. What the buffer is made with
// is the transform, the format and the count, so the cascade changes those, one at a time then together, and nothing else (the usage stays: the present blits and
// draws into the images). A driver that takes the first create info never gets here
#pragma once
#include <stdint.h>

#define SWFB_MAX 24
#define SWFB_ROUNDS 3   // swapchains refused in full this many times (each a window change or a retry): the game ends with a notice (swfb_exit)
#define SWFB_IDENTITY 0x1u   // VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR
#define SWFB_OPAQUE 0x1u     // VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR
#define SWFB_INHERIT 0x8u    // VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR

typedef struct { uint32_t transform, format, alpha, images; const char *what; } swfb_try;   // format 0: the first try's

static inline int swfb_add(swfb_try *t, int n, int max, uint32_t tr, uint32_t f, uint32_t a, uint32_t im, const char *what) {
    if (n >= max) return n;
    for (int i = 0; i < n; i++) if (t[i].transform == tr && t[i].format == f && t[i].alpha == a && t[i].images == im) return n;   // (no try twice)
    t[n] = (swfb_try){tr, f, a, im, what}; return n + 1;
}
// pre / alpha0 / images0: the refused try's; fmts: the surface's other formats (sRGB nonlinear colour space), in its order
static inline int swfb_plan(swfb_try *t, int max, uint32_t pre, uint32_t transforms, const uint32_t *fmts, uint32_t nfmt, uint32_t alphas, uint32_t min_images, uint32_t images0) {
    int n = 0;
    uint32_t a0 = alphas & SWFB_OPAQUE ? SWFB_OPAQUE : alphas & SWFB_INHERIT ? SWFB_INHERIT : (alphas & (0u - alphas));
    uint32_t idn = transforms & SWFB_IDENTITY ? SWFB_IDENTITY : pre;
    uint32_t mi = min_images ? min_images : images0;
    n = swfb_add(t, n, max, idn, 0, a0, images0, "no pre-rotation: the window's own size");
    for (uint32_t i = 0; i < nfmt; i++) n = swfb_add(t, n, max, pre, fmts[i], a0, images0, "another surface format");
    for (uint32_t i = 0; i < nfmt; i++) n = swfb_add(t, n, max, idn, fmts[i], a0, images0, "another surface format, no pre-rotation");
    if (alphas & SWFB_INHERIT) n = swfb_add(t, n, max, idn, 0, SWFB_INHERIT, images0, "inherited composite alpha");
    n = swfb_add(t, n, max, pre, 0, a0, mi, "the surface's minimum image count");
    n = swfb_add(t, n, max, idn, 0, a0, mi, "no pre-rotation, the minimum image count");
    for (uint32_t i = 0; i < nfmt; i++) n = swfb_add(t, n, max, idn, fmts[i], a0, mi, "another format, no pre-rotation, the minimum image count");
    return n;
}
