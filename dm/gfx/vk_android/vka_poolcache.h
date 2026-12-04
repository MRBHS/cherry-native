// EVOLVED: 286 item 1a — the reuse cache of placed pool memory (vka_mem.c), free of Vulkan for the host test t_android_poolfast. When the game finalizes a pool, the
// Vulkan memory of each segment only it held is kept here (unmapped, its buffer bound) instead of freed. A later placement of exactly the same range [lo, lo + n) with the
// same memory type takes it back: no vkCreateBuffer, no vkAllocateMemory (the driver's allocation commits and clears the pages: most of a placement's time). The new
// pool's bytes are still copied into it from the guest before it is mapped over the range (vka_mem.c place), so its content is what the game wrote, never the old pool's.
// Only the same guest address: the memory is not imported from a host pointer (VK_EXT_external_memory_host is not used: it is the driver's memory mapped over the guest
// range with VK_EXT_map_memory_placed), but the Adreno driver's vkFreeMemory takes down the range of the memory's last placed map (vka_mem.c unplace), so memory mapped
// at one address and later at another would take the wrong range down when freed; at the same address the last map is the one range it ever had.
// Bounded: DM_VK_POOL_REUSE_MB bytes (512) and PC_N entries, least recently put out first; an entry over a range that anything else is about to be placed or joined over,
// or that the host gives back, goes out first (the caller frees it with the swap that keeps the guest's pages: vka_mem.c reuse_evict)
#pragma once
#include <stdint.h>
#include <string.h>
enum { PC_N = 64 };
typedef struct { uint64_t lo, n, mem, buf, tick; uint32_t type; } pc_ent;
typedef struct { pc_ent e[PC_N]; int n; uint64_t bytes, cap, tick; } pc_cache;
static inline void pc_drop(pc_cache *c, int i, pc_ent *out) { if (out) *out = c->e[i]; c->bytes -= c->e[i].n; c->e[i] = c->e[--c->n]; }
// The entry for exactly [lo, lo + n) of type t, taken out into *out: 1, else 0
static inline int pc_take(pc_cache *c, uint64_t lo, uint64_t n, uint32_t t, pc_ent *out) {
    for (int i = 0; i < c->n; i++) if (c->e[i].lo == lo && c->e[i].n == n && c->e[i].type == t) { pc_drop(c, i, out); return 1; }
    return 0;
}
// Entries over [lo, hi) other than an exact match of the range (which pc_take answers), into ev[] (at most max): the caller frees them. Returns their count
static inline int pc_overlap(pc_cache *c, uint64_t lo, uint64_t hi, int keep_exact, pc_ent *ev, int max) {
    int k = 0;
    for (int i = 0; i < c->n && k < max;) {
        pc_ent *x = &c->e[i];
        if (x->lo < hi && lo < x->lo + x->n && !(keep_exact && x->lo == lo && x->lo + x->n == hi)) { pc_drop(c, i, &ev[k++]); continue; }
        i++;
    }
    return k;
}
// Put e in; the least recently put entries that no longer fit (bytes over the cap, or the table full) into ev[] (at most max) for the caller to free. Returns their count,
// or -1 when e itself is larger than the cap or overlaps an entry (not kept: the caller frees it, the 285 path)
static inline int pc_put(pc_cache *c, const pc_ent *e, pc_ent *ev, int max) {
    if (!c->cap || e->n > c->cap) return -1;
    for (int i = 0; i < c->n; i++) if (c->e[i].lo < e->lo + e->n && e->lo < c->e[i].lo + c->e[i].n) return -1;
    int k = 0;
    while ((c->bytes + e->n > c->cap || c->n == PC_N) && c->n && k < max) {
        int o = 0; for (int i = 1; i < c->n; i++) if (c->e[i].tick < c->e[o].tick) o = i;
        pc_drop(c, o, &ev[k++]);
    }
    if (c->bytes + e->n > c->cap || c->n == PC_N) return -1;
    c->e[c->n] = *e; c->e[c->n].tick = ++c->tick; c->n++; c->bytes += e->n;
    return k;
}
// Everything down to `keep` bytes (0: all), least recently put first, into ev[]
static inline int pc_trim(pc_cache *c, uint64_t keep, pc_ent *ev, int max) {
    int k = 0;
    while (c->bytes > keep && c->n && k < max) { int o = 0; for (int i = 1; i < c->n; i++) if (c->e[i].tick < c->e[o].tick) o = i; pc_drop(c, o, &ev[k++]); }
    return k;
}
// 286 item 1b — the pools placed by ranges: from DM_VK_POOL_RANGE_MIN_MB (16) up to the smaller of the parts minimum (the 285 band, DM_VK_PLACE_PART_MB, keeps its own
// granule) and the join cap (a pool whose parts are placed and then wholly asked for is joined into one at the replay's next submission: it must fit one join), in
// granules of DM_VK_POOL_RANGE_GRANULE_MB (2). 1 = this pool is in the band
static inline int pc_range_band(uint64_t size, uint64_t min, uint64_t part_min, uint64_t join_cap, uint64_t granule) {
    uint64_t top = part_min && part_min < join_cap ? part_min : join_cap;
    return min && granule && size >= min && size >= 2 * granule && (!part_min || size < part_min) && size <= top;
}
