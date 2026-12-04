// EVOLVED: 289 part D — the RAM saver sequence (Low End + DM_MEM_FILEBACK_KINDS=shader,texture): a pool goes to the file (raw maps: the shadow keeps its old answer),
// its pages are written back and dropped (pagemap: not present), a placement takes the range and punches the piece. Before 289 the shadow answered for the range and,
// once the piece left the table, SKIP_ZERO skipped its dropped pages (zeros in the placed memory). Now: the shadow does not answer and every page is copied
#include "../../gfx/vk_android/vka_fbever.h"
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
static int bad;
static fbever S;
// the decisions vka_mem.c takes for [lo, hi): shadow allowed, SKIP_ZERO allowed (in_table: a piece in the table now, 287's fb_overlaps)
static int shadow_ok(uintptr_t lo, uintptr_t hi) { return !fbever_overlaps(&S, lo, hi); }
static int skip_ok(uintptr_t lo, uintptr_t hi, int in_table) { return !in_table && !fbever_overlaps(&S, lo, hi); }
int main(void) {
    const uintptr_t P = 0x1000, lo = 0x200000000ull, hi = lo + 64 * P;
    CHECK(shadow_ok(lo, hi) && skip_ok(lo, hi, 0), "a range never file-backed keeps the shadow and SKIP_ZERO");
    fbever_add(&S, lo, hi);   // fb_pool moved it to the file
    CHECK(!shadow_ok(lo + 4 * P, lo + 8 * P), "file-backed now: no shadow answer");
    CHECK(!skip_ok(lo, hi, 1), "file-backed now: every page copied");
    // the placement punched the piece: out of the table (288 then skipped its dropped pages)
    CHECK(!skip_ok(lo, hi, 0), "after the punch: every page still copied");
    CHECK(!shadow_ok(lo, lo + P), "after the punch: still no shadow answer");
    CHECK(shadow_ok(hi, hi + P) && skip_ok(hi, hi + P, 0), "the next range keeps both");
    fbever_add(&S, hi, hi + 4 * P); CHECK(S.n == 1 && S.hi[0] == hi + 4 * P, "touching ranges merge");
    for (int i = 0; i < 100; i++) fbever_add(&S, 0x300000000ull + (uintptr_t)i * 16 * P, 0x300000000ull + (uintptr_t)i * 16 * P + P);
    CHECK(fbever_overlaps(&S, lo, lo + P) && fbever_overlaps(&S, 0x300000000ull + 99 * 16 * P, 0x300000000ull + 99 * 16 * P + 1), "a full set still covers every range it had");
    {   // the cause, on real memory: a file-backed (MAP_SHARED) page the kernel dropped reads as untouched in /proc/self/pagemap but holds data
        const size_t N = 16 * 4096; int fd = (int)syscall(SYS_memfd_create, "fbever", 0);
        uint8_t *m = fd >= 0 && !ftruncate(fd, (off_t)N) ? mmap(NULL, N, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0) : MAP_FAILED;
        int pm = open("/proc/self/pagemap", O_RDONLY);
        if (m == MAP_FAILED || pm < 0) printf("(real-memory check skipped: fd %d map %d pagemap %d: %s)\n", fd, m != MAP_FAILED, pm, strerror(errno));
        else {
            for (size_t i = 0; i < N; i++) m[i] = (uint8_t)(i * 7 + 1);
            msync(m, N, MS_SYNC); madvise(m, N, MADV_DONTNEED);   // (written back and dropped: what the RAM saver's sync_file_range and reclaim do)
            int untouched = 0; for (size_t p = 0; p < N / 4096; p++) { uint64_t e = 0; if (pread(pm, &e, 8, (off_t)(((uintptr_t)m / 4096 + p) * 8)) == 8 && !(e >> 62)) untouched++; }
            uint8_t *to = calloc(1, N); fbever_add(&S, (uintptr_t)m, (uintptr_t)m + N);
            for (size_t p = 0; p < N / 4096; p++) { uint64_t e = 0; int needed = pread(pm, &e, 8, (off_t)(((uintptr_t)m / 4096 + p) * 8)) != 8 || (e >> 62);
                if (needed || !skip_ok((uintptr_t)m + p * 4096, (uintptr_t)m + (p + 1) * 4096, 0)) memcpy(to + p * 4096, m + p * 4096, 4096); }
            int same = !memcmp(to, m, N);
            printf("real memory: %d of %zu dropped shared pages read as untouched (288 SKIP_ZERO would zero them); 289 copy %s\n", untouched, N / 4096, same ? "matches" : "DIFFERS");
            CHECK(same, "the placed copy of a file-backed range differs from its data");
            free(to); munmap(m, N); close(pm); close(fd);
        }
    }
    if (bad) { fprintf(stderr, "t_android_fbever: FAIL (%d)\n", bad); return 1; }
    printf("t_android_fbever: ok\n"); return 0;
}