// EVOLVED: 276 item 1 — mesh draws through compute across render conditions (DM_VK_MESH_EMU_COND, vka_exec.c memu_walk / vka_memu_draw.inc vka_memu_skip), on the
// batch's real record order (vka_memu_order.h). A synthetic stream: render conditions true, false and unknown, mesh draws after each, one record met twice (first under a
// false condition, then a true one). The look-ahead (mode 1) crosses the conditions and prepares every hoistable draw; the replay draws only those whose condition holds
// (unknown draws, as rc_known), takes the entry of a skipped one without drawing, and each drawn meeting reads its own entry. Every compute is recorded before the first draw
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "../../gfx/vk_android/vka_memu_order.h"

enum { COND, MESH };
enum { T, F, U };   // condition: true, false, unknown (not known on the CPU: draws, as rc_known)
typedef struct { int kind, val, hoist; int id; } rec;

static int ev[256], nev;   // events: 1000 + entry = a compute, entry = a draw of that entry
static void walk(const rec *r, int n, vka_memu_order *o, int mode) {   // memu_walk, MEMU_ADD + MEMU_MESH
    vka_memu_order_reset(o); int cond = 0;
    for (int i = 0; i < n; i++) {
        if (r[i].kind == COND) { if (!mode) break; cond = 1; continue; }
        if (cond && !r[i].hoist) break;   // (memu_hoistable: the look-ahead stops)
        int e = vka_memu_order_add(o, &r[i]); assert(e >= 0);
    }
    for (int e = 0; e < o->n; e++) ev[nev++] = 1000 + e;   // the batch's computes, before the pass
}
static void replay(const rec *r, int n, vka_memu_order *o, int *drawn) {
    int skip = 0;
    for (int i = 0; i < n; i++) {
        if (r[i].kind == COND) { skip = r[i].val == F; continue; }
        if (skip) { vka_memu_order_take(o, &r[i]); continue; }        // vka_memu_skip: taken, not drawn
        int e = vka_memu_order_take(o, &r[i]); assert(e >= 0);         // vka_memu_cur
        ev[nev++] = e; drawn[i] = 1;
    }
}
int main(void) {
    // c(T) m0 m1 | c(F) m2 m3(=record X) | c(U) m4 | c(T) X again (the same record: a second meeting) m5
    rec r[] = {{COND, T, 0, -1}, {MESH, 0, 1, 0}, {MESH, 0, 1, 1}, {COND, F, 0, -1}, {MESH, 0, 1, 2}, {MESH, 0, 1, 3}, {COND, U, 0, -1}, {MESH, 0, 1, 4},
               {COND, T, 0, -1}, {MESH, 0, 1, 6}};
    int n = (int)(sizeof r / sizeof *r);
    vka_memu_order o; int drawn[16] = {0};
    nev = 0; walk(r, n, &o, 1);
    assert(o.n == 6);   // every mesh draw prepared in one batch: the conditions did not stop the look-ahead
    replay(r, n, &o, drawn);
    // only the draws whose condition holds (true or unknown) drew, in stream order
    int want[16] = {0}; want[1] = want[2] = want[7] = want[9] = 1;
    for (int i = 0; i < n; i++) assert(drawn[i] == want[i]);
    // every compute before the first draw; the draws read their own entries in order (the skipped ones were taken, not drawn)
    int first_draw = -1; for (int k = 0; k < nev; k++) if (ev[k] < 1000) { first_draw = k; break; }
    assert(first_draw == 6); for (int k = 0; k < first_draw; k++) assert(ev[k] >= 1000);
    int exp[] = {0, 1, 4, 5}; for (int k = 0; k < 4; k++) assert(ev[first_draw + k] == exp[k]);

    // a record met twice: skipped at its first meeting, drawn at its second; the second must read the second entry
    rec x = {MESH, 0, 1, 9};
    vka_memu_order_reset(&o); vka_memu_order_add(&o, &x); vka_memu_order_add(&o, &x);
    vka_memu_order_take(&o, &x);                                 // the first meeting, skipped by its condition (vka_memu_skip)
    assert(vka_memu_order_take(&o, &x) == 1);                    // the second meeting draws its own entry

    // a draw past a condition whose shaders are not hoistable stops the look-ahead there (as past a barrier)
    rec s[] = {{MESH, 0, 1, 0}, {COND, T, 0, -1}, {MESH, 0, 0, 1}, {MESH, 0, 1, 2}};
    nev = 0; walk(s, 4, &o, 1); assert(o.n == 1);
    // mode 0 (275): the look-ahead stops at the condition
    nev = 0; walk(r, n, &o, 0); assert(o.n == 0);
    puts("t_android_memu_cond: ok");
    return 0;
}
