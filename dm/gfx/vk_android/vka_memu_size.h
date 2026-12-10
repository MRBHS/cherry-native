// SPDX-FileCopyrightText: Copyright 2026 Banana Native
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Mesh draws through compute (vka_memu.c): how large an arena a submission's mesh draws get, decided before they run. A workgroup that does not fit the arena is not
// drawn, and the host learns the room a submission asked for only after it ran, so the arena is sized ahead from what earlier submissions asked for. The key is the
// submission's place among the mesh-using submissions of its frame (slot): its demand changes smoothly from frame to frame. demand: what that slot asked for lately
// (vka_memu_size_seen); hint: the most it asked for in an earlier run ($DM_TEMP/vk_mesh_arena.txt, used for the first frames of a run). Plain C, no Vulkan:
// unit-tested on the Mac (dm/host/tests t_android_memu).
#ifndef VKA_MEMU_SIZE_H
#define VKA_MEMU_SIZE_H
#include <stdint.h>

enum { VKA_MEMU_SLOTS = 8, VKA_MEMU_SIZE_STEP = 1u << 18 };   // slots kept (later submissions of a frame share the last); sizes in 1 MiB steps (words)
// The words an arena for the slot should have: 1.5 times the larger of demand and hint, in whole MiB, at least start, at most maxw (DM_VK_MESH_EMU_MB)
static inline uint32_t vka_memu_size_want(uint64_t demand, uint64_t hint, uint32_t start, uint32_t maxw) {
    uint64_t d = demand > hint ? demand : hint, w = d + d / 2;
    w = (w + VKA_MEMU_SIZE_STEP - 1) / VKA_MEMU_SIZE_STEP * VKA_MEMU_SIZE_STEP;
    if (w < start) w = start;
    if (start > maxw || w > maxw) w = maxw;
    return (uint32_t)w;
}
// A slot's demand after a submission of it asked for asked words: a rise is taken at once, a fall slowly (1/64 of the gap a submission), so one quiet frame does not
// shrink what the next busy one gets
static inline uint64_t vka_memu_size_seen(uint64_t demand, uint64_t asked) { return asked >= demand ? asked : demand - (demand - asked) / 64; }
// The most mesh draws a batch takes (now cur) after a submission ended whose largest batch asked for asked words of an arena that can have maxw at most, and that
// was made with batches of at most used draws: half of used (8 at least) when it outgrew the limit, and never more than now. Halved from the size that submission
// was made with, not from the current one: the submissions still in flight when the first overflow is read were made with the old size and report the same overflow
static inline int vka_memu_cap_after(int cur, uint64_t asked, uint32_t maxw, int used) { int n = used / 2 > 8 ? used / 2 : 8; return asked > maxw && n < cur ? n : cur; }
#endif
