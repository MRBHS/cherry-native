// EVOLVED: 273 — §13.4, the memory arbiter (the idea of Longshot's, written for this replay; vka_memarb.c): one place that reads the device budget and the pools the
// replay holds (images, scratch, placed guest memory, sparse tiles), logs `[mem] budget` every 600 presents, and gives memory back in order when the budget fills: at
// 90 % idle staging (scratch blocks no submission is using) and free blocks (the image cache down to its pressed target), at 97 % also dead render targets (released
// at once rather than after 3 s). Once pressed it stays pressed until VKMA_CALM readings in a row are under 90 %, so a reading that dips does not flap it.
// Header-only decision for dm/gfx/tests/t_memarb.c
#pragma once
#include <stdint.h>

enum { VKMA_CALM = 60, VKMA_STAGING = 1, VKMA_BLOCKS = 2, VKMA_DEAD_RT = 4 };
typedef struct { int level, calm; } vkma;   // level 0 calm, 1 past 90 %, 2 past 97 %
// One reading: what to give back now (VKMA_* bits)
static inline int vkma_step(vkma *s, uint64_t usage, uint64_t budget) {
    if (!budget) return 0;
    uint64_t pm = usage * 1000 / budget;   // per mille
    if (pm >= 970) { s->level = 2; s->calm = 0; }
    else if (pm >= 900) { if (s->level < 1) s->level = 1; s->calm = 0; }
    else if (s->level && ++s->calm >= VKMA_CALM) { s->level = 0; s->calm = 0; }
    return s->level >= 2 ? VKMA_STAGING | VKMA_BLOCKS | VKMA_DEAD_RT : s->level == 1 ? VKMA_STAGING | VKMA_BLOCKS : 0;
}
