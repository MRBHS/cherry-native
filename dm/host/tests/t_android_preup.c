// EVOLVED: 286 item 2 — the pre-upload decisions (dm/gfx/vk_android/vka_preup.h) on a model of the dirty tracker: register -> pre-upload -> first use with no write
// takes the ready image; register -> a write -> first use takes the 285 path; a pre-upload not finished, a first use the 285 path would not upload (a render target, a
// soft texture), another storage or pool generation, all take the 285 path. The staging budget refuses past it, and DM_VK_TEX_PREUPLOAD=0 (budget 0) queues nothing
#include "../../gfx/vk_android/vka_preup.h"
#include <stdio.h>

#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
static uint64_t gen = 1, page_gen[64];   // the tracker: a generation, and the generation of each page's last write
static uint64_t dirty_now(void) { return ++gen; }
static void write_page(int p) { page_gen[p] = ++gen; }
static int dirty_since(int p0, int p1, uint64_t stamp) { for (int p = p0; p < p1; p++) if (page_gen[p] > stamp) return 1; return 0; }
int main(void) {
    int bad = 0;
    // register -> pre-upload (stamp, protect, read, submit) -> first use with no write: the ready image
    pu_key k = {PU_QUEUED, 77, 0x1000, 0x40000, 0xabc, 3, 0};
    CHECK(pu_decide(&k, 0x1000, 0x40000, 0xabc, 3, 1, 0) == PU_LATE, "queued: not late");
    k.state = PU_BUSY; k.stamp = dirty_now();
    CHECK(pu_decide(&k, 0x1000, 0x40000, 0xabc, 3, 1, dirty_since(0, 16, k.stamp)) == PU_LATE, "deswizzling: not late");
    k.state = PU_READY;
    CHECK(pu_decide(&k, 0x1000, 0x40000, 0xabc, 3, 1, dirty_since(0, 16, k.stamp)) == PU_USE, "ready, no write: not used");
    // register -> a write after the stamp -> first use: the 285 path
    write_page(5);
    CHECK(pu_decide(&k, 0x1000, 0x40000, 0xabc, 3, 1, dirty_since(0, 16, k.stamp)) == PU_CHANGED, "written after the stamp: used");
    // a write before the stamp is in the pre-upload's content: still used
    pu_key k2 = {PU_READY, 78, 0x2000, 0x40000, 0xabc, 3, 0}; write_page(20); k2.stamp = dirty_now();
    CHECK(pu_decide(&k2, 0x2000, 0x40000, 0xabc, 3, 1, dirty_since(16, 32, k2.stamp)) == PU_USE, "a write before the stamp made it unusable");
    // what the 285 path would not upload: a render target first, a soft texture
    CHECK(pu_decide(&k2, 0x2000, 0x40000, 0xabc, 3, 0, 0) == PU_NOTFIT, "not ST_TRACK: used");
    // another storage, size, descriptor or pool generation
    CHECK(pu_decide(&k2, 0x3000, 0x40000, 0xabc, 3, 1, 0) == PU_CHANGED, "another storage: used");
    CHECK(pu_decide(&k2, 0x2000, 0x80000, 0xabc, 3, 1, 0) == PU_CHANGED, "another size: used");
    CHECK(pu_decide(&k2, 0x2000, 0x40000, 0xabd, 3, 1, 0) == PU_CHANGED, "another descriptor: used");
    CHECK(pu_decide(&k2, 0x2000, 0x40000, 0xabc, 4, 1, 0) == PU_CHANGED, "another pool generation: used");
    // cancelled, or none
    k2.state = PU_DEAD; CHECK(pu_decide(&k2, 0x2000, 0x40000, 0xabc, 3, 1, 0) == PU_NONE, "a cancelled one used");
    CHECK(pu_decide(NULL, 0, 0, 0, 0, 1, 0) == PU_NONE, "none");
    // 287 item 4: a texture at 0x12340200, 0x30a00 bytes (not 64 KiB aligned, nor 4 KiB) is pre-uploaded: no alignment rule; untracked or a GPU write pending is refused by name
    { pu_facts f = {0, 0, 0, 0, 0, 0, 1, 1, 0, 0}; uint64_t mem = 0x12340200, sz = 0x30a00; CHECK(mem % 65536 && sz % 65536 && pu_check(&f) == PU_R_OK, "an unaligned texture refused (%d)", pu_check(&f));
      pu_key ku = {PU_READY, 90, mem, sz, 1, 1, dirty_now()}; CHECK(pu_decide(&ku, mem, sz, 1, 1, 1, 0) == PU_USE, "unaligned, unwritten: not used"); write_page(40); CHECK(pu_decide(&ku, mem, sz, 1, 1, 1, dirty_since(32, 48, ku.stamp)) == PU_CHANGED, "unaligned, written after the stamp: used");
      f.tracked = 0; CHECK(pu_check(&f) == PU_R_UNTRACKED, "untracked"); f.tracked = 1; f.gw = 1; CHECK(pu_check(&f) == PU_R_GW, "gw"); }
    // the budget
    CHECK(pu_admit(1 << 20, 0, 256u << 20) && !pu_admit(1 << 20, 256u << 20, 256u << 20) && !pu_admit(100 << 10, 0, 256u << 20) && !pu_admit(1 << 20, 0, 0), "admit");
    if (bad) { fprintf(stderr, "t_android_preup: FAIL (%d)\n", bad); return 1; }
    printf("t_android_preup: ok\n"); return 0;
}
