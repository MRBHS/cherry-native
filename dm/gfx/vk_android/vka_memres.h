// EVOLVED: 287 item 6 — the pool memory reserve (DM_VK_POOL_RESERVE) and the copy that skips untouched pages (DM_VK_POOL_SKIP_ZERO), vka_mem.c; free of Vulkan for the
// host test t_android_memres.
// 6a. Placement sizes are learned (mr_learn: each size placed, counted; saved to DM_TEMP/vk_pool_sizes.txt, as the learned view formats are) and the vk-memres thread
// keeps one new block (VkBuffer + VkDeviceMemory, made and never mapped) of each size seen at least twice, the most placed first, up to 600 MB. A placement of that
// size and memory type takes it (no buffer, allocation or bind on the placing thread). Safety: a block enters the reserve only when the thread makes it, and leaves it
// for good when taken (mr_take): the Adreno driver's vkFreeMemory takes down the range of a memory's last placed map (vka_mem.c unplace), so a block that was ever
// mapped is freed only through the give-back's swap, never kept here. A never-mapped block has no range, so the reserve can free it whenever (memory pressure)
// 6b. pagemap bits 63 (present) and 62 (swapped): a page with neither was never touched (anonymous memory reads it as zero), so the copy into new driver memory (zero,
// checked once at start) skips it. Pages of file-backed pieces are read from the file when not present: never skipped
#pragma once
#include <stdint.h>
#include <string.h>
enum { MR_SIZES = 64, MR_BLOCKS = 32 };
typedef struct { uint64_t size; uint32_t type, seen; } mr_size;
typedef struct { uint64_t size, buf, mem; uint32_t type; } mr_block;
typedef struct { mr_size s[MR_SIZES]; int ns; mr_block b[MR_BLOCKS]; int nb; uint64_t bytes, cap; } mr_tab;
// A placement of size bytes and type: counted. 1 = the size reached 2 now (worth saving)
static inline int mr_learn(mr_tab *t, uint64_t size, uint32_t type) {
    for (int i = 0; i < t->ns; i++) if (t->s[i].size == size && t->s[i].type == type) return ++t->s[i].seen == 2;
    if (t->ns == MR_SIZES) { int lo = 0; for (int i = 1; i < t->ns; i++) if (t->s[i].seen < t->s[lo].seen) lo = i; t->s[lo] = (mr_size){size, type, 1}; return 0; }
    t->s[t->ns++] = (mr_size){size, type, 1}; return 0;
}
// The size the reserve should make next (0 none): the most placed size seen twice or more that has no block, if it fits under the cap
static inline uint64_t mr_want(const mr_tab *t, uint32_t *type) {
    int best = -1;
    for (int i = 0; i < t->ns; i++) {
        if (t->s[i].seen < 2 || t->bytes + t->s[i].size > t->cap) continue;
        int have = 0; for (int k = 0; k < t->nb; k++) have |= t->b[k].size == t->s[i].size && t->b[k].type == t->s[i].type;
        if (!have && (best < 0 || t->s[i].seen > t->s[best].seen)) best = i;
    }
    if (best < 0 || t->nb == MR_BLOCKS) return 0;
    *type = t->s[best].type; return t->s[best].size;
}
// A block the reserve made (never mapped): kept. 0 = no room (the caller frees it)
static inline int mr_put_new(mr_tab *t, const mr_block *b) { if (t->nb == MR_BLOCKS || t->bytes + b->size > t->cap) return 0; t->b[t->nb++] = *b; t->bytes += b->size; return 1; }
// A placement takes the block of exactly this size and type: it leaves the reserve for good (1), else 0
static inline int mr_take(mr_tab *t, uint64_t size, uint32_t type, mr_block *out) {
    for (int i = 0; i < t->nb; i++) if (t->b[i].size == size && t->b[i].type == type) { *out = t->b[i]; t->bytes -= t->b[i].size; t->b[i] = t->b[--t->nb]; return 1; }
    return 0;
}
// Every block out (memory pressure; the caller frees them, safe: none was mapped). Returns how many into out
static inline int mr_drain(mr_tab *t, mr_block *out, int max) { int k = 0; while (t->nb && k < max) { out[k++] = t->b[--t->nb]; t->bytes -= out[k - 1].size; } return k; }
// 6b: page i of a run is copied unless its pagemap entry says neither present nor swapped (e: the 64-bit entry; ok: the entry was read)
static inline int mr_page_needed(uint64_t e, int ok) { return !ok || (e >> 62) != 0; }
