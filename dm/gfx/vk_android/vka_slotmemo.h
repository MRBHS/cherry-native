// EVOLVED: 287 item 7 — the slot memo by texture ID (vka_tex.c slot_refresh_rec, DM_VK_SLOT_MEMO), free of Vulkan for the host test t_android_slotmemo.
// For texture ID id, the key (the image object, its serial and the registration's view hash: what the slot's view is made from) whose view slot_refresh_rec last left
// in the pool table's slot. A refresh with the same key finds it without the texture lock and skips view_of and the lock (the slot holds that view already). Any
// write of the slot by any path (slot_put_locked) clears the ID's entry first, and a new serial or image is another key: the next refresh does the work. Lock-free reads:
// the entry is cleared (id 0) before the key changes and the id is stored last (release), so a reader that sees the id sees its key
#pragma once
#include <stdatomic.h>
#include <stdint.h>
enum { SM_N = 1 << 16 };
typedef struct { _Atomic uint32_t id; _Atomic uint64_t key; } sm_ent;
typedef struct { sm_ent e[SM_N]; } sm_tab;
static inline sm_ent *sm_at(sm_tab *t, uint32_t id) { return &t->e[(id * 2654435761u) >> 16 & (SM_N - 1)]; }
static inline int sm_hit(sm_tab *t, uint32_t id, uint64_t key) {
    sm_ent *e = sm_at(t, id);
    if (atomic_load_explicit(&e->id, memory_order_acquire) != id) return 0;
    uint64_t k = atomic_load_explicit(&e->key, memory_order_relaxed);
    return k == key && atomic_load_explicit(&e->id, memory_order_acquire) == id;
}
static inline void sm_clear(sm_tab *t, uint32_t id) { sm_ent *e = sm_at(t, id); if (atomic_load_explicit(&e->id, memory_order_relaxed) == id) atomic_store_explicit(&e->id, 0, memory_order_release); }
static inline void sm_put(sm_tab *t, uint32_t id, uint64_t key) {
    sm_ent *e = sm_at(t, id);
    atomic_store_explicit(&e->id, 0, memory_order_release); atomic_store_explicit(&e->key, key, memory_order_relaxed); atomic_store_explicit(&e->id, id, memory_order_release);
}
