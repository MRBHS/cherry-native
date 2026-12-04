// EVOLVED: 273 — DM_NVN_VIS_NEED (../vk_android/vka_visneed.h): which draws count samples. A model of NVN's counter over op streams (R reset, P report, D draw drawing s samples):
// the reported values with the switch on (draws not counted where vkvn_need says no report sees them) equal those with every draw counted, for Ocarina's pattern (reset,
// draw, report around each queried draw, many draws between) and 20,000 random streams; Ocarina's pattern counts far fewer draws; off counts all of them
#include "../vk_android/vka_visneed.h"
#include <stdio.h>
#include <string.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static unsigned rng = 273; static unsigned rnd(void) { rng = rng * 1103515245u + 12345u; return rng >> 8; }

typedef struct { const char *s; int i; } cur;
static int next(void *c_) { cur *c = c_; char k = c->s[c->i]; if (!k) return VKVN_END; c->i++; return k == 'R' ? VKVN_RESET : k == 'P' ? VKVN_REPORT : VKVN_OTHER; }
// Reports of a stream; *counted the draws counted. on: the switch
static int replay(const char *s, int on, unsigned long long *out, int *counted) {
    int counting = 0, need = 1, n = 0; unsigned long long acc = 0; *counted = 0;
    for (int i = 0; s[i]; i++) {
        if (s[i] == 'R') { counting = 1; acc = 0; cur c = {s, i + 1}; need = vkvn_need(on, next, &c); }
        else if (s[i] == 'P') { out[n++] = counting ? acc : 1; cur c = {s, i + 1}; if (counting) need = vkvn_need(on, next, &c); }
        else if (counting && need) { acc += (unsigned long long)(s[i] - '0'); ++*counted; }
    }
    return n;
}

int main(void) {
    static char s[4096]; unsigned long long a[1024], b[1024]; int ca, cb;
    // Ocarina: R D P around each queried draw, 20 scene draws between
    int k = 0; for (int q = 0; q < 100; q++) { s[k++] = 'R'; s[k++] = '3'; s[k++] = 'P'; for (int d = 0; d < 20; d++) s[k++] = '5'; } s[k] = 0;
    int na = replay(s, 0, a, &ca), nb = replay(s, 1, b, &cb);
    CHECK(na == nb && !memcmp(a, b, sizeof a[0] * (size_t)na), "Ocarina's pattern: the same reports");
    CHECK(ca == 2100 && cb == 120, "off counts every draw after the first reset (%d), on the queried ones and the last 20, which run to the end (%d)", ca, cb);
    // two reports with no reset between: the draws between them are needed
    strcpy(s, "R2P4P"); na = replay(s, 1, a, &ca); CHECK(na == 2 && a[0] == 2 && a[1] == 6 && ca == 2, "report, draws, report: counted (%llu %llu)", a[0], a[1]);
    strcpy(s, "R2P4"); replay(s, 1, a, &ca); CHECK(ca == 2, "draws after the last report to the end: counted (the next submission may report)");
    int bad = 0;
    for (int t = 0; t < 20000; t++) {
        int n = 1 + (int)(rnd() % 60); for (int i = 0; i < n; i++) { unsigned r = rnd() % 10; s[i] = r < 2 ? 'R' : r < 4 ? 'P' : (char)('0' + rnd() % 9); } s[n] = 0;
        na = replay(s, 0, a, &ca); nb = replay(s, 1, b, &cb);
        if (na != nb || memcmp(a, b, sizeof a[0] * (size_t)na) || cb > ca) bad++;
    }
    CHECK(!bad, "random streams: %d differ", bad);
    printf("visibility need: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
