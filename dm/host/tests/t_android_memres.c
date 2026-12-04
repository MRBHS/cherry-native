// EVOLVED: 287 item 6 — the pool memory reserve and the page skip (dm/gfx/vk_android/vka_memres.h): sizes seen twice get a block, the most placed first, under the cap;
// a placement takes a block for good (a used block never goes back: mr_put_new only takes blocks the thread made); the pressure drain empties it. 6b on this process's own
// /proc/self/pagemap: untouched pages of a fresh anonymous map are skipped, written pages are copied, and so are pages swapped out (bit 62) and unread entries
#define _GNU_SOURCE
#include "../../gfx/vk_android/vka_memres.h"
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
int main(void) {
    int bad = 0; mr_tab t = {.cap = 600ull << 20}; uint32_t ty;
    const uint64_t MB = 1 << 20;
    CHECK(!mr_learn(&t, 202 * MB, 3) && mr_learn(&t, 202 * MB, 3), "a size seen twice not flagged");
    mr_learn(&t, 305 * MB, 3); mr_learn(&t, 305 * MB, 3); mr_learn(&t, 305 * MB, 3); mr_learn(&t, 8 * MB, 3);
    CHECK(mr_want(&t, &ty) == 305 * MB, "the most placed size not first");
    mr_block b1 = {305 * MB, 1, 1, 3}; CHECK(mr_put_new(&t, &b1), "put 305");
    CHECK(mr_want(&t, &ty) == 202 * MB, "then 202");
    mr_block b2 = {202 * MB, 2, 2, 3}; CHECK(mr_put_new(&t, &b2), "put 202");
    CHECK(mr_want(&t, &ty) == 0, "the 8 MB seen once wanted, or over the cap");
    mr_block b3 = {202 * MB, 9, 9, 3}; CHECK(!mr_put_new(&t, &b3), "over 600 MB kept");
    mr_block got; CHECK(mr_take(&t, 202 * MB, 3, &got) && got.mem == 2, "take 202");
    CHECK(!mr_take(&t, 202 * MB, 3, &got), "a taken block taken again");
    CHECK(!mr_take(&t, 305 * MB, 4, &got), "another memory type taken");
    CHECK(mr_want(&t, &ty) == 202 * MB, "the taken size not made again");
    mr_block out[8]; CHECK(mr_drain(&t, out, 8) == 1 && t.nb == 0 && t.bytes == 0, "drain");
    // 6b on this process's pagemap
    long pg = sysconf(_SC_PAGESIZE); int n = 16; uint8_t *m = mmap(NULL, (size_t)n * pg, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    m[3 * pg] = 1; m[9 * pg] = 2;   // two pages written
    int pm = open("/proc/self/pagemap", O_RDONLY); uint64_t e[16]; ssize_t r = pm >= 0 ? pread(pm, e, sizeof e, (off_t)((uintptr_t)m / pg * 8)) : -1;
    if (r == (ssize_t)sizeof e) {
        int need = 0; for (int i = 0; i < n; i++) need += mr_page_needed(e[i], 1);
        CHECK(mr_page_needed(e[3], 1) && mr_page_needed(e[9], 1), "a written page skipped");
        CHECK(need == 2, "%d pages copied of 16 (2 written)", need);
    } else printf("t_android_memres: /proc/self/pagemap not readable here: the pagemap part only checks the rule\n");
    CHECK(mr_page_needed(1ull << 62, 1) && mr_page_needed(1ull << 63, 1) && !mr_page_needed(0, 1) && mr_page_needed(0, 0), "the rule (swapped, present, untouched, unread)");
    if (bad) { fprintf(stderr, "t_android_memres: FAIL (%d)\n", bad); return 1; }
    printf("t_android_memres: ok\n"); return 0;
}
