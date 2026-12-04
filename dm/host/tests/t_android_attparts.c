// EVOLVED: 273 — DM_VK_ATTACHMENT_PARTS (vka_attparts.h): which pass ends are narrowed and to what. Off, a NaN scan, shader writes or a game barrier in the pass keep the
// full ALL_COMMANDS / MEMORY_WRITE barrier; an attachment-only pass gets the graphics stages and the write access of exactly the attachment classes it bound. Each narrowed
// barrier is checked against Vulkan's rule that a source access is supported by a source stage (colour writes by COLOR_ATTACHMENT_OUTPUT, depth by the fragment tests,
// all inside ALL_GRAPHICS), and a model pass shows every read and write the pass made is ordered before the next consumer
#include "../../gfx/vk_android/vka_attparts.h"
#include <stdio.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    for (int on = 0; on < 2; on++) for (int nan = 0; nan < 2; nan++) for (int sw = 0; sw < 2; sw++) for (int gb = 0; gb < 2; gb++)
        for (int cb = 0; cb < 2; cb++) for (int db = 0; db < 2; db++) {
            vkap_bar b = vkap_pass_end(on, nan, sw, gb, cb, db);
            int narrow = on && !nan && !sw && !gb;
            CHECK(b.narrowed == narrow, "narrowed %d expected %d (on %d nan %d sw %d gb %d)", b.narrowed, narrow, on, nan, sw, gb);
            if (!narrow) { CHECK(b.src_stages == VK_PIPELINE_STAGE_ALL_COMMANDS_BIT && b.src_access == VK_ACCESS_MEMORY_WRITE_BIT, "full barrier kept"); continue; }
            CHECK(b.src_stages == VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT, "graphics stages: every read and write of the pass ordered");
            CHECK(!(b.src_access & ~(VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT)), "attachment writes only");
            if (cb) CHECK(b.src_access & VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, "a bound colour target's writes are made available");
            if (db) CHECK(b.src_access & VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, "a bound depth target's writes are made available");
            if (cb && !db) CHECK(b.src_access == VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, "colour only");
            if (db && !cb) CHECK(b.src_access == VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, "depth only");
        }
    printf("attachment parts: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
