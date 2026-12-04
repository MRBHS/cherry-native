// EVOLVED: 287 item 2 — the protection shadow (dm/gfx/vk_android/vka_protshadow.h) against this process's own /proc/self/maps: a sequence of maps, protections,
// unprotections, a "placement" (the range mapped read-write again and its protections put back) and a give-back (unmapped, mapped again) keeps the shadow equal to the
// text; a forced difference is found and corrected from the text; an unknown page sends the read to the text
#define _GNU_SOURCE
#include "../../gfx/vk_android/vka_protshadow.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>
#include <errno.h>
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); bad++; } } while (0)
static int text_runs(uintptr_t lo, uintptr_t hi, ps_run *out, int max) {   // as vka_mem.c prot_runs_text
    FILE *f = fopen("/proc/self/maps", "re"); if (!f) return 0; char ln[512]; int n = 0; uintptr_t at = lo;
    while (at < hi && fgets(ln, sizeof ln, f)) { unsigned long a, b; char pm[8]; if (sscanf(ln, "%lx-%lx %7s", &a, &b, pm) != 3 || b <= at) continue; if (a >= hi) break;
        if (a > at) { out[n++] = (ps_run){at, a, PS_UNMAPPED}; at = a; }
        int p = (pm[0] == 'r' ? PROT_READ : 0) | (pm[1] == 'w' ? PROT_WRITE : 0) | (pm[2] == 'x' ? PROT_EXEC : 0); uintptr_t e = b < hi ? b : hi;
        if (n && out[n - 1].prot == p && out[n - 1].hi == at) out[n - 1].hi = e; else if (n < max) out[n++] = (ps_run){at, e, p}; at = e; }
    fclose(f); if (at < hi && n < max) out[n++] = (ps_run){at, hi, PS_UNMAPPED}; return n;
}
static ps_tab T; static int bad;
static void mp(uintptr_t a, size_t n, int prot) { if (!mprotect((void *)a, n, prot)) ps_set(&T, a, n, prot); else ps_set(&T, a, n, PS_UNKNOWN); }
static void same(const char *what) {
    ps_run a[256], b[256]; int na = ps_runs(&T, T.lo, T.hi, a, 256), nb = text_runs(T.lo, T.hi, b, 256);
    CHECK(na > 0 && ps_diff(a, na, b, nb) < 0, "%s: shadow %d runs, text %d runs, first difference %d", what, na, nb, na > 0 ? ps_diff(a, na, b, nb) : -9);
}
int main(void) {
    size_t pg = (size_t)getpagesize(), N = 256 * pg;
    uint8_t *m = mmap(NULL, N, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (m == MAP_FAILED) return 1;
    T.lo = (uintptr_t)m; T.hi = T.lo + N; T.shift = (unsigned)__builtin_ctzl(pg); T.pg = calloc(256, 1);
    ps_set(&T, T.lo, N, PROT_READ | PROT_WRITE); same("mapped");
    for (int i = 0; i < 40; i++) mp(T.lo + (size_t)(i * 5) * pg, 3 * pg, PROT_READ); same("40 protections");
    for (int i = 0; i < 40; i += 2) mp(T.lo + (size_t)(i * 5 + 1) * pg, pg, PROT_READ | PROT_WRITE); same("unprotections");
    // a placement: the range made read-write (the driver's map), then its protections put back
    ps_run r[256]; int nr = ps_runs(&T, T.lo + 50 * pg, T.lo + 120 * pg, r, 256); CHECK(nr > 0, "runs");
    mp(T.lo + 50 * pg, 70 * pg, PROT_READ | PROT_WRITE); for (int i = 0; i < nr; i++) if (r[i].prot >= 0) mp(r[i].lo, r[i].hi - r[i].lo, r[i].prot); same("placement");
    // a give-back: unmapped (the driver's free: unknown in the shadow), then mapped again read-write and its protections put back
    munmap(m + 130 * pg, 20 * pg); ps_set(&T, T.lo + 130 * pg, 20 * pg, PS_UNKNOWN);
    ps_run u[256]; CHECK(ps_runs(&T, T.lo, T.hi, u, 256) == -1, "an unknown page did not send the read to the text");
    mmap(m + 130 * pg, 20 * pg, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0); ps_set(&T, T.lo + 130 * pg, 20 * pg, PROT_READ | PROT_WRITE);
    mp(T.lo + 131 * pg, 2 * pg, PROT_READ); same("give-back");
    // DEF-A A1: join alias then join alias (vka_mem.c join_alias): the runs read, made read-only for the copy, the new memory's fd mapped read-write over the
    // range (a raw mmap: the shadow is told RW, as the fix does), the runs put back (prot_apply skips read-write runs). The second join must read as the text does
    for (int k = 0; k < 2; k++) {
        uintptr_t jl = T.lo + 150 * pg; size_t jn = 40 * pg;
        ps_run jr[256]; int nj = ps_runs(&T, jl, jl + jn, jr, 256); CHECK(nj > 0, "join %d: runs", k);
        for (int i = 0; i < nj; i++) if (jr[i].prot >= 0 && (jr[i].prot & PROT_WRITE)) mp(jr[i].lo, jr[i].hi - jr[i].lo, jr[i].prot & ~PROT_WRITE);
        FILE *tf = tmpfile(); int fd = tf ? dup(fileno(tf)) : -1; if (tf) fclose(tf);   // (a shared file map, as the exported memory's fd)
        CHECK(fd >= 0 && !ftruncate(fd, (off_t)jn), "join %d: file (errno %d)", k, errno);
        void *q = mmap((void *)jl, jn, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0); CHECK(q == (void *)jl, "join %d: map", k); close(fd);
        ps_set(&T, jl, jn, PROT_READ | PROT_WRITE);   // the fix (vka_mem.c join_alias)
        for (int i = 0; i < nj; i++) if (jr[i].prot >= 0 && jr[i].prot != (PROT_READ | PROT_WRITE)) mp(jr[i].lo, jr[i].hi - jr[i].lo, jr[i].prot);
        same(k ? "join alias after join alias" : "join alias");
    }
    // a forced difference: found against the text and corrected from it
    mprotect(m + 200 * pg, 4 * pg, PROT_READ);   // (a change the shadow did not see)
    ps_run a[256], b[256]; int na = ps_runs(&T, T.lo, T.hi, a, 256), nb = text_runs(T.lo, T.hi, b, 256), d = ps_diff(a, na, b, nb);
    CHECK(d >= 0, "the forced difference was not found");
    for (int i = 0; i < nb; i++) ps_set(&T, b[i].lo, b[i].hi - b[i].lo, b[i].prot);   // corrected from the text
    same("corrected");
    if (bad) { fprintf(stderr, "t_android_protshadow: FAIL (%d)\n", bad); return 1; }
    printf("t_android_protshadow: ok\n"); return 0;
}
