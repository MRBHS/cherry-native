// EVOLVED: 286 item 9a — "[m] repass:": two passes of one frame that draw the same set of draws (vka_draw.c rpx_*), free of Vulkan for the host test t_android_repass.
// Each pass keeps: its draws, the occlusion queries begun in it, its distinct pipelines (program triples), its attachments, and three order-sensitive hashes over its draws:
// geo (what is drawn: the vertex / mesh programs, the counts, first index / vertex, base vertex, instances, the index and indirect addresses), full (geo and the pixel
// program, the depth function and the colour mask) and src (where each draw came from: its op record in the submitted command memory). Two passes with the same geo
// hash and at least RPX_MIN draws are a repeat; full equal: identical commands; src equal: the same op records replayed twice (the replay; or the game submitting
// the same command memory twice, told apart by the submission count), src different: the game issued the draws twice (e.g. a depth prepass then the colour pass).
// made: draws the replay itself added in the pass (vka_draw.c prepass_draw / prepass_side: the mesh prepass workaround on Qualcomm's driver)
#pragma once
#include <stdint.h>
enum { RPX_MAX = 160, RPX_MIN = 64 };
typedef struct { uint64_t geo, full, src, att[4]; uint32_t draws, queries, pipes, made, sub; int natt; } rpx_pass;
static inline uint64_t rpx_mix(uint64_t h, uint64_t v) { h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2); h *= 0xBF58476D1CE4E5B9ull; return h ^ (h >> 31); }
// The repeat with the most draws (b after a), 1 = found
static inline int rpx_find(const rpx_pass *p, int n, int *a, int *b) {
    int best = -1, ba = -1, bb = -1;
    for (int j = 1; j < n; j++) for (int i = 0; i < j; i++)
        if (p[i].draws >= RPX_MIN && p[i].draws == p[j].draws && p[i].geo == p[j].geo && (int)p[j].draws > best) { best = (int)p[j].draws; ba = i; bb = j; }
    if (best < 0) return 0;
    *a = ba; *b = bb; return 1;
}
// Who made the second: 0 the game (other op records), 1 the replay (the same op records within one submission of them), 2 the game submitting the same command memory again
static inline int rpx_origin(const rpx_pass *a, const rpx_pass *b) { return a->src != b->src ? 0 : a->sub == b->sub ? 1 : 2; }
