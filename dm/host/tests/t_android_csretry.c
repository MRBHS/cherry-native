// EVOLVED: 273 — a compute pipeline the compiler refuses is tried again without the optimizer, then from the adapted module, and a key every try refused is kept per
// driver and version so it is never sent again (vka_csretry.h). The simulated compiler refuses a synthetic module the way 891.14 refused d731a68214175cbc
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "../../gfx/vk_android/vka_csretry.h"

typedef struct { int accept_mode; int calls[VKCR_MODES]; } sim;   // accept_mode: the first mode the compiler takes (VKCR_MODES: none)
static int sim_try(void *c, int mode) { sim *s = c; s->calls[mode]++; return mode >= s->accept_mode ? 0 : -13; }

int main(void) {
    char dir[] = "/tmp/csretryXXXXXX"; assert(mkdtemp(dir));
    vkcr_faults f; int mode, skipped;
    vkcr_path(&f, dir, 8, 0x8037b00e);   // Qualcomm (driverID 8), 891.14
    assert(strstr(f.path, "driver_faults-8-8037b00e.txt"));

    sim a = {VKCR_BASE}; assert(vkcr_run(&f, 0x1111, sim_try, &a, 1, &mode, &skipped) == 0 && mode == VKCR_BASE && a.calls[1] == 0);   // made at once: no retry
    sim b = {VKCR_NOOPT}; assert(vkcr_run(&f, 0x2222, sim_try, &b, 1, &mode, &skipped) == 0 && mode == VKCR_NOOPT && b.calls[2] == 0);   // made with the optimizer off
    sim c = {VKCR_ADAPTED}; assert(vkcr_run(&f, 0xd731a68214175cbcull, sim_try, &c, 1, &mode, &skipped) == 0 && mode == VKCR_ADAPTED);   // the foliage case: adapted
    assert(!strcmp(VKCR_MODE_NAMES[mode], "adapted module") && f.n == 0);
    sim d = {VKCR_MODES}; assert(vkcr_run(&f, 0x4444, sim_try, &d, 1, &mode, &skipped) == -13 && !skipped && d.calls[0] == 1 && d.calls[1] == 1 && d.calls[2] == 1);   // refused by every try
    assert(f.n == 1 && vkcr_has(&f, 0x4444));
    sim e = {VKCR_MODES}; assert(vkcr_run(&f, 0x4444, sim_try, &e, 1, &mode, &skipped) == -13 && skipped && e.calls[0] == 0);   // not sent again in this run
    sim g = {VKCR_ADAPTED}; assert(vkcr_run(&f, 0x5555, sim_try, &g, 0, &mode, &skipped) == -13 && g.calls[2] == 0 && vkcr_has(&f, 0x5555));   // no adapted module here

    vkcr_faults f2; vkcr_path(&f2, dir, 8, 0x8037b00e);   // the next run, same driver: the list comes from the file
    sim h = {VKCR_BASE}; assert(vkcr_run(&f2, 0x4444, sim_try, &h, 1, &mode, &skipped) == -13 && skipped && h.calls[0] == 0 && f2.n == 2);
    vkcr_faults f3; vkcr_path(&f3, dir, 8, 0x8034a02c);   // another driver version: its own list, the key is tried
    sim k = {VKCR_BASE}; assert(vkcr_run(&f3, 0x4444, sim_try, &k, 1, &mode, &skipped) == 0 && !skipped);
    unlink(f2.path);   // deleting the file sends the keys again
    vkcr_faults f4; vkcr_path(&f4, dir, 8, 0x8037b00e);
    sim m = {VKCR_BASE}; assert(vkcr_run(&f4, 0x4444, sim_try, &m, 1, &mode, &skipped) == 0 && m.calls[0] == 1);
    unlink(f3.path); rmdir(dir);
    printf("t_android_csretry: base, optimizer off, adapted module, driver_faults per driver and version, persisted and cleared: ok\n");
    return 0;
}
