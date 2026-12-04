// EVOLVED: 273 — DM_VK_NAN_GUARD's game half: a pixel shader's float colour outputs kept finite. Before every OpStore of a whole float scalar or vector into an Output
// variable, the value goes through OpIsNan / OpIsInf / OpLogicalOr / OpSelect against a null constant: a NaN or an infinity is stored as 0. Ocarina of Time's bloom and
// exposure passes average the picture; one non-finite texel turned a whole area white (Longshot's rule "float colour outputs kept finite", reimplemented). Integer outputs
// and stores through access chains are left as they are. Free of Vulkan: t_android_nanguard.c checks it.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { NG_OpTypeBool = 20, NG_OpTypeFloat = 22, NG_OpTypeVector = 23, NG_OpTypePointer = 32, NG_OpConstantNull = 46, NG_OpFunction = 54, NG_OpVariable = 59,
       NG_OpStore = 62, NG_OpIsNan = 156, NG_OpIsInf = 157, NG_OpLogicalOr = 166, NG_OpSelect = 169, NG_StorageOutput = 3 };

typedef struct { uint32_t *w; size_t n, cap; } ng_buf;
static inline int ng_put(ng_buf *b, uint32_t v) {
    if (b->n == b->cap) { size_t c = b->cap ? b->cap * 2 : 1024; uint32_t *p = (uint32_t *)realloc(b->w, c * 4); if (!p) return 0; b->w = p; b->cap = c; }
    b->w[b->n++] = v; return 1;
}

// in: n words. Returns a new module (*on words, caller frees) or NULL when nothing is to be guarded (*guarded = 0) or the module is malformed
static inline uint32_t *vka_nanguard(const uint32_t *in, size_t n, size_t *on, int *guarded) {
    *on = 0; *guarded = 0;
    if (!in || n < 5 || in[0] != 0x07230203u) return NULL;
    uint32_t bound = in[3];
    // ids: float types, vector types of float (component count), output pointers to them, output variables of those pointers
    uint8_t *isfloat = (uint8_t *)calloc(bound, 1), *outvar = (uint8_t *)calloc(bound, 1);
    uint32_t *veccount = (uint32_t *)calloc(bound, 4), *ptrto = (uint32_t *)calloc(bound, 4), *vartype = (uint32_t *)calloc(bound, 4);
    if (!isfloat || !outvar || !veccount || !ptrto || !vartype) { free(isfloat); free(outvar); free(veccount); free(ptrto); free(vartype); return NULL; }
    uint32_t boolt = 0, bvec[5] = {0}; size_t first_fn = 0; int any = 0;
    for (size_t i = 5; i < n;) {
        uint32_t len = in[i] >> 16, op = in[i] & 0xffff; if (!len || i + len > n) { any = -1; break; }
        const uint32_t *o = in + i;
        if (op == NG_OpTypeFloat && o[1] < bound) isfloat[o[1]] = 1;
        else if (op == NG_OpTypeBool) boolt = o[1];
        else if (op == NG_OpTypeVector && o[1] < bound && o[2] < bound) { if (isfloat[o[2]]) veccount[o[1]] = o[3]; else if (o[2] == boolt && o[3] < 5) bvec[o[3]] = o[1]; }
        else if (op == NG_OpTypePointer && o[1] < bound && o[2] == NG_StorageOutput && o[3] < bound && (isfloat[o[3]] || veccount[o[3]])) ptrto[o[1]] = o[3];
        else if (op == NG_OpVariable && o[2] < bound && o[3] == NG_StorageOutput && o[1] < bound && ptrto[o[1]]) { outvar[o[2]] = 1; vartype[o[2]] = ptrto[o[1]]; }
        else if (op == NG_OpFunction && !first_fn) first_fn = i;
        else if (op == NG_OpStore && first_fn && o[1] < bound && outvar[o[1]]) any = any < 0 ? any : 1;
        i += len;
    }
    uint32_t *out = NULL;
    if (any == 1 && first_fn) {
        ng_buf b = {0}; uint32_t next = bound;
        // the types and constants the guard needs, before the first function: bool, bool vectors, a null of each guarded type
        uint32_t need_bool = boolt ? boolt : next++, nb[5] = {0};
        uint32_t *nullof = (uint32_t *)calloc(bound, 4);   // the null constant of each guarded type
        for (size_t i = 0; i < first_fn; i++) ng_put(&b, in[i]);
        if (!boolt) { ng_put(&b, 2u << 16 | NG_OpTypeBool); ng_put(&b, need_bool); }
        for (uint32_t c = 2; c <= 4; c++) { nb[c] = bvec[c]; if (!nb[c]) { nb[c] = next++; ng_put(&b, 4u << 16 | NG_OpTypeVector); ng_put(&b, nb[c]); ng_put(&b, need_bool); ng_put(&b, c); } }
        for (uint32_t v = 0; v < bound && nullof; v++) if (outvar[v] && !nullof[vartype[v]]) { nullof[vartype[v]] = next++; ng_put(&b, 3u << 16 | NG_OpConstantNull); ng_put(&b, vartype[v]); ng_put(&b, nullof[vartype[v]]); }
        for (size_t i = first_fn; i < n;) {
            uint32_t len = in[i] >> 16, op = in[i] & 0xffff; const uint32_t *o = in + i;
            if (op == NG_OpStore && o[1] < bound && outvar[o[1]] && nullof) {
                uint32_t t = vartype[o[1]], c = veccount[t], bt = c ? nb[c] : need_bool, isn = next++, isi = next++, orr = next++, sel = next++;
                ng_put(&b, 4u << 16 | NG_OpIsNan); ng_put(&b, bt); ng_put(&b, isn); ng_put(&b, o[2]);
                ng_put(&b, 4u << 16 | NG_OpIsInf); ng_put(&b, bt); ng_put(&b, isi); ng_put(&b, o[2]);
                ng_put(&b, 5u << 16 | NG_OpLogicalOr); ng_put(&b, bt); ng_put(&b, orr); ng_put(&b, isn); ng_put(&b, isi);
                ng_put(&b, 6u << 16 | NG_OpSelect); ng_put(&b, t); ng_put(&b, sel); ng_put(&b, orr); ng_put(&b, nullof[t]); ng_put(&b, o[2]);
                ng_put(&b, in[i]); ng_put(&b, o[1]); ng_put(&b, sel); for (uint32_t k = 3; k < len; k++) ng_put(&b, o[k]);   // (memory operands kept)
                (*guarded)++;
            } else for (uint32_t k = 0; k < len; k++) ng_put(&b, o[k]);
            i += len;
        }
        free(nullof);
        if (b.w && b.n > 5) { b.w[3] = next; out = b.w; *on = b.n; } else free(b.w);
    }
    free(isfloat); free(outvar); free(veccount); free(ptrto); free(vartype);
    return out;
}
