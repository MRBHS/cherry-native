// A program's shader libraries made ahead (dm/gfx/vk_android/vka_libsahead.h; vka_pso.c la_main, DM_VK_PSO_LIBS_AHEAD): the state they are made with comes from the
// pipeline keys met before, the pre-rasterization part last seen with the vertex shader and the fragment part last seen with the fragment shader, else the most
// frequent of each; nothing outside the two parts reaches the key; a program a pipeline already has is known
#include "../../gfx/vk_android/vka_predict.h"
#include <stdio.h>
#include <string.h>

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { g_fail++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { RGBA8 = 37, RGBA16F = 97, D32 = 126 };

// A pipeline key with every field set, so a merge that leaks one shows
static vka_gkey full_key(uint8_t gl, uint32_t cfmt) {
    vka_gkey k; memset(&k, 0, sizeof k);
    k.cfmt[0] = cfmt; k.dfmt = D32; k.ncolor = 1; k.samples = 1; k.topo = 3; k.poly_mode = 0; k.depth_clamp = 1; k.a2c = 0; k.logic_en = 1; k.logic_op = 3;
    k.gl_depth = gl; k.fs_variant = 2; k.alpha_func = 5; k.gs_fx = 0; k.vin_u = 0x10; k.vin_s = 0x20;
    for (int i = 0; i < 5; i++) { k.tex_u[i] = 1ull << i; k.tex_s[i] = 1ull << (i + 8); }
    k.att[0].en = 1; k.att[0].mask = 0xf; k.vin_static = 1; k.va[0].used = 1; k.va[0].fmt = 100; k.vb[0].used = 1; k.vb[0].stride = 16;
    return k;
}

static void test_last_seen_donor(void) {
    vkla_state s; vkla_init(&s);
    uint64_t a[5] = {0xa1, 0xf1}, b[5] = {0xa2, 0xf2};
    vka_gkey ka = full_key(1, RGBA8), kb = full_key(0, RGBA16F);
    vkla_learn(&s, a, &ka, 1); vkla_learn(&s, b, &kb, 1);
    vka_gkey g;
    CHECK(vkla_guess(&s, 0xa1, 0xf2, 0, &g), "a donor for known shaders");
    CHECK(g.gl_depth == 1 && g.cfmt[0] == RGBA16F, "the vertex shader's pre-rasterization part and the fragment shader's fragment part (gl %u, cfmt %u)", g.gl_depth, g.cfmt[0]);
    vka_gkey kc = full_key(0, RGBA8); uint64_t c[5] = {0xa1, 0xf3};
    vkla_learn(&s, c, &kc, 1);
    CHECK(vkla_guess(&s, 0xa1, 0xf2, 0, &g) && g.gl_depth == 0, "the part last seen with the vertex shader wins over an earlier one");
    CHECK(vkla_prog_has(&s.known, a) && vkla_prog_has(&s.known, c), "learned programs are known");
    uint64_t d[5] = {0xa4, 0xf4}; vka_gkey kd = full_key(1, RGBA8);
    vkla_learn(&s, d, &kd, 0);
    CHECK(!vkla_prog_has(&s.known, d) && vkla_guess(&s, 0xa4, 0xf4, 0, &g) && g.gl_depth == 1, "learned without known: a donor, its program not known");
    free(s.pre_by_vs.e); free(s.fs_by_fs.e); free(s.known.k);
}

static void test_most_frequent_fallback(void) {
    vkla_state s; vkla_init(&s);
    vka_gkey g;
    CHECK(!vkla_guess(&s, 1, 2, 0, &g), "no record at all: no donor");
    vka_gkey k1 = full_key(1, RGBA8), k2 = full_key(0, RGBA16F);
    for (uint64_t i = 1; i <= 3; i++) { uint64_t key[5] = {0x100 + i, 0x200 + i}; vkla_learn(&s, key, &k2, 1); }
    uint64_t one[5] = {0x300, 0x400}; vkla_learn(&s, one, &k1, 1);   // seen last, but once
    CHECK(vkla_guess(&s, 0x999, 0x998, 0, &g), "unknown shaders take the most frequent parts");
    CHECK(g.gl_depth == 0 && g.cfmt[0] == RGBA16F, "the most frequent part, not the last one (gl %u, cfmt %u)", g.gl_depth, g.cfmt[0]);
    CHECK(vkla_guess(&s, 0x300, 0x998, 0, &g) && g.gl_depth == 1 && g.cfmt[0] == RGBA16F, "a known vertex shader with an unknown fragment shader mixes the two");
    free(s.pre_by_vs.e); free(s.fs_by_fs.e); free(s.known.k);
}

static void test_merge_keeps_only_the_parts(void) {
    vka_gkey k = full_key(1, RGBA8), m, want; vkla_pre p; vkla_fs f;
    vkla_pre_of(&k, &p); vkla_fs_of(&k, &f); vkla_merge(&p, &f, 1, &m);
    memset(&want, 0, sizeof want);
    memcpy(want.cfmt, k.cfmt, sizeof want.cfmt); want.dfmt = k.dfmt; want.sfmt = k.sfmt; want.ncolor = k.ncolor; want.samples = k.samples; want.depth_clamp = k.depth_clamp;
    want.a2c = k.a2c; want.gl_depth = k.gl_depth; want.fs_variant = k.fs_variant; want.alpha_func = k.alpha_func; want.gs_fx = k.gs_fx; want.vin_u = k.vin_u; want.vin_s = k.vin_s;
    want.poly_mode = k.poly_mode; memcpy(want.tex_u, k.tex_u, sizeof want.tex_u); memcpy(want.tex_s, k.tex_s, sizeof want.tex_s); want.vin_static = 1;
    CHECK(!memcmp(&m, &want, sizeof m), "the merged key holds the two parts and vin_static, nothing else");
    CHECK(m.topo == 0 && m.logic_en == 0 && m.att[0].en == 0 && m.va[0].used == 0 && m.vb[0].stride == 0, "topology, logic op, blend and vertex input stay zero");
}

static void test_tally_cap(void) {
    vkla_tally *t = calloc(1, sizeof *t); t->vsize = sizeof(vkla_pre);
    vkla_pre p; memset(&p, 0, sizeof p);
    for (int i = 0; i < VKLA_TALLY_CAP; i++) { p.vin_u = (uint32_t)i; vkla_tally_add(t, &p); }
    p.vin_u = 7; vkla_tally_add(t, &p);
    CHECK(t->n == VKLA_TALLY_CAP && t->over == 0, "the cap's worth of distinct parts kept");
    p.vin_u = 100000; vkla_tally_add(t, &p); vkla_tally_add(t, &p); vkla_tally_add(t, &p);
    CHECK(t->n == VKLA_TALLY_CAP && t->over == 3, "past the cap a new part is not counted (%d kept, %llu over)", t->n, (unsigned long long)t->over);
    vkla_pre b; memcpy(&b, vkla_tally_best(t), sizeof b);
    CHECK(b.vin_u == 7, "the most frequent stays one of those kept (%u)", b.vin_u);
    free(t);
}

static void test_known_programs(void) {
    vkla_progs s; memset(&s, 0, sizeof s);
    uint64_t a[5] = {1, 2, 0, 0, 0}, b[5] = {1, 2, 0, 0, 3}, z[5] = {0};
    CHECK(!vkla_prog_has(&s, a), "an empty set has nothing");
    CHECK(vkla_prog_add(&s, a) && vkla_prog_has(&s, a), "added, then had");
    CHECK(!vkla_prog_has(&s, b), "another geometry shader is another program");
    vkla_prog_add(&s, a);
    CHECK(s.n == 1, "added twice, kept once");
    CHECK(vkla_prog_add(&s, z) && !vkla_prog_has(&s, z) && s.n == 1, "no stage at all is never a program");
    for (uint64_t i = 0; i < 5000; i++) { uint64_t k[5] = {i + 10, i * 3 + 1, 0, 0, i & 7}; vkla_prog_add(&s, k); }
    int all = 1; for (uint64_t i = 0; i < 5000; i++) { uint64_t k[5] = {i + 10, i * 3 + 1, 0, 0, i & 7}; all &= vkla_prog_has(&s, k); }
    CHECK(all && s.n == 5001 && vkla_prog_has(&s, a), "grown past its first table, every program still found (%zu)", s.n);
    free(s.k);
}

static void test_predicted_recipe(void) {
    vkpr_recipe rows[5] = {0}, guess;
    for (unsigned i = 0; i < 5; i++) {
        rows[i].r = (pwrec){.kind = VKA_PW_GFX, .klen = sizeof(vka_gkey), .key = {1 + i, 10 + i}};
        rows[i].k = full_key(1, i < 3 ? RGBA8 : RGBA16F);
    }
    rows[3].k.att[2].mask = 7;
    rows[3].k.vb[0].stride = 96;
    rows[4].r.inst[1] = 2;   // instanced: never a donor
    rows[4].k.att[3].mask = 5;
    vkpr_model m = {0}; unsigned votes;
    CHECK(vkpr_train(&m, rows, 5, 1, NULL), "learn five full keys");
    pwrec p = {.kind = VKA_PW_GFX, .key = {90, 13}};
    CHECK(vkpr_guess(&m, &p, &guess, &votes) && votes == 1, "shared fragment wins over global frequency");
    CHECK(!memcmp(guess.r.key, p.key, sizeof p.key) && !guess.r.inst[0] && !guess.r.inst[1] &&
          !memcmp(&guess.k, &rows[3].k, sizeof guess.k), "complete donor bytes with the declared stages");
    p.key[1] = 14;
    CHECK(vkpr_guess(&m, &p, &guess, &votes) && !votes && guess.k.cfmt[0] == RGBA8 && !guess.k.att[3].mask && !guess.r.inst[1],
          "an instanced recipe lends no state, even to a program sharing its shader");
    CHECK(!vkpr_guess(&m, &rows[4].r, &guess, &votes), "an instanced recipe's program is still known");
    p.key[1] = 99;
    CHECK(vkpr_guess(&m, &p, &guess, &votes) && !votes && guess.k.cfmt[0] == RGBA8, "unknown stages use the modal whole state");
    CHECK(!vkpr_guess(&m, &rows[2].r, &guess, &votes), "known program skipped");
    p.key[2] = 78;
    CHECK(!vkpr_guess(&m, &p, &guess, &votes), "no donor with this stage shape");
    vkpr_free(&m);
}

// <cache>.progs is read only whole: a record cut off, a byte changed, another build or a count that does not match the length is refused
static void test_progs_file(void) {
    struct { vkpr_progs_hdr h; uint64_t rec[3][5]; } f;
    vkpr_progs_header(&f.h, "0400486024DEC000", "build-a");
    for (int i = 0; i < 3; i++) for (int j = 0; j < 5; j++) f.rec[i][j] = 100 * i + j + 1;
    vkpr_progs_seal(&f.h, f.rec, 3);
    vkpr_progs_hdr want; vkpr_progs_header(&want, "0400486024DEC000", "build-a");
    CHECK(vkpr_progs_check(&f, sizeof f, &want) == 3, "a whole file is read");
    CHECK(vkpr_progs_check(&f, sizeof f - 5 * sizeof(uint64_t), &want) < 0, "a whole record cut off is refused");
    CHECK(vkpr_progs_check(&f, sizeof f - 1, &want) < 0, "a partial record is refused");
    CHECK(vkpr_progs_check(&f, sizeof f.h - 1, &want) < 0, "a cut header is refused");
    f.rec[1][2] ^= 1;
    CHECK(vkpr_progs_check(&f, sizeof f, &want) < 0, "a changed byte is refused (checksum)");
    f.rec[1][2] ^= 1;
    vkpr_progs_seal(&f.h, f.rec, 2);
    CHECK(vkpr_progs_check(&f, sizeof f, &want) < 0, "a count that does not match the length is refused");
    vkpr_progs_seal(&f.h, f.rec, 3);
    vkpr_progs_header(&want, "0400486024DEC000", "build-b");
    CHECK(vkpr_progs_check(&f, sizeof f, &want) < 0, "another build's file is refused");
}

// The profile's bundled list (vk_progs.bin): the .progs format of any game build, refused for another title or a changed byte, its programs joined with the device's
static void test_progs_bundled(void) {
    struct { vkpr_progs_hdr h; uint64_t rec[3][5]; } dev, bun;
    vkpr_progs_header(&dev.h, "0400486024DEC000", "build-a");
    vkpr_progs_header(&bun.h, "0400486024DEC000", NULL);   // (dm/tools/vk_prewarm.py progs writes no build)
    for (int i = 0; i < 3; i++) for (int j = 0; j < 5; j++) { dev.rec[i][j] = 100 * i + j + 1; bun.rec[i][j] = 100 * (i + 2) + j + 1; }   // bun: dev's last program, then two new ones
    vkpr_progs_seal(&dev.h, dev.rec, 3); vkpr_progs_seal(&bun.h, bun.rec, 3);
    vkpr_progs_hdr want; vkpr_progs_header(&want, "0400486024DEC000", NULL);
    CHECK(vkpr_progs_read(&bun, sizeof bun, &want, 1) == 3, "the bundled list is read");
    vkpr_progs_header(&want, "0400486024DEC000", "build-b");
    CHECK(vkpr_progs_read(&bun, sizeof bun, &want, 1) == 3 && vkpr_progs_read(&dev, sizeof dev, &want, 1) == 3, "with any game build");
    CHECK(vkpr_progs_check(&dev, sizeof dev, &want) < 0, "the device's own file still needs its build");
    vkpr_progs_header(&want, "040077201BE50000", NULL);
    CHECK(vkpr_progs_read(&bun, sizeof bun, &want, 1) < 0, "another title's list is refused");
    vkpr_progs_header(&want, "0400486024DEC000", NULL);
    bun.rec[2][4] ^= 1;
    CHECK(vkpr_progs_read(&bun, sizeof bun, &want, 1) < 0, "a damaged list is refused (checksum)");
    bun.rec[2][4] ^= 1;
    static vkpr_decls t; unsigned added = 0;
    for (int i = 0; i < 3; i++) vkpr_declare(&t, dev.rec[i]);
    for (int i = 0; i < 3; i++) added += vkpr_declare(&t, bun.rec[i]);
    CHECK(vkpr_decl_count(&t) == 5 && added == 2, "the device's and the bundled programs joined, each once");
}

// <cache>.pstore: the header names the driver's cache, the library and the key layout; an entry is read only whole, with a plain graphics recipe
static void test_store_format(void) {
    uint8_t uuid[16] = {1, 2, 3}; vkps_hdr a, b;
    vkps_header(&a, uuid, 77); vkps_header(&b, uuid, 77);
    CHECK(!memcmp(&a, &b, sizeof a), "the same driver and library give the same header");
    uuid[15] = 9; vkps_header(&b, uuid, 77);
    CHECK(memcmp(&a, &b, sizeof a), "another driver cache UUID gives another header (the store is discarded)");
    uuid[15] = 0; vkps_header(&b, uuid, 78);
    CHECK(memcmp(&a, &b, sizeof a), "another library gives another header");
    struct { pwrec r; vka_gkey k; } rec; memset(&rec, 0, sizeof rec);
    rec.r = (pwrec){.kind = VKA_PW_GFX, .klen = sizeof(vka_gkey), .key = {1, 10}}; rec.k = full_key(0, RGBA8); rec.k.vin_static = 1;
    uint8_t blob[64]; memset(blob, 5, sizeof blob);
    vkps_ent e = {sizeof rec, sizeof blob, vkps_sum(&rec, sizeof rec, blob, sizeof blob)};
    uint64_t off = sizeof a, whole = off + sizeof e + sizeof rec + sizeof blob;
    CHECK(vkps_ent_ok(&e, (const uint8_t *)&rec, off, whole), "a whole entry is read");
    CHECK(!vkps_ent_ok(&e, (const uint8_t *)&rec, off, whole - 1), "an entry whose blob is cut off is not");
    blob[3]++;
    CHECK(vkps_sum(&rec, sizeof rec, blob, sizeof blob) != e.sum, "a changed blob byte changes the sum (checked when it is loaded)");
    rec.r.inst[1] = 2;
    CHECK(!vkps_ent_ok(&e, (const uint8_t *)&rec, off, whole), "an instanced recipe is refused");
    rec.r.inst[1] = 0; rec.r.klen--;
    CHECK(!vkps_ent_ok(&e, (const uint8_t *)&rec, off, whole), "a recipe whose length disagrees with the head is refused");
    rec.r.klen++; e.blen = 0;
    CHECK(!vkps_ent_ok(&e, (const uint8_t *)&rec, off, whole), "an entry with no blob is refused");
}

// The declared programs' table: each once, no key no entry, a full table drops the rest
static void test_declarations(void) {
    static vkpr_decls t;
    uint64_t k[5] = {5, 6, 0, 0, 0};
    CHECK(vkpr_declare(&t, k) == 1 && vkpr_declare(&t, k) == 0 && vkpr_decl_count(&t) == 1, "a program is kept once");
    CHECK(!memcmp(t.rec[0], k, sizeof k) && t.ok[0], "its keys are published");
    uint64_t none[5] = {0};
    CHECK(vkpr_declare(&t, none) == 0 && vkpr_decl_count(&t) == 1, "no first stage, no entry");
    unsigned added = 1;
    for (uint64_t i = 0; i < 2 * VKPR_DECLS; i++) { k[0] = 1000 + i; added += vkpr_declare(&t, k) == 1; }
    CHECK(added == VKPR_DECLS && vkpr_decl_count(&t) == VKPR_DECLS, "a full table drops the rest");
}

static void test_predicted_compute(void) {
    struct { pwrec r; vka_pw_images masks; } donor = {
        .r = {.kind = VKA_PW_CS_IMAGE, .key = {25}, .klen = sizeof(vka_pw_images)},
        .masks = {.uint_mask = 8, .sint_mask = 4}
    };
    vkpr_model m = {0}; vkpr_recipe guess; unsigned votes;
    CHECK(vkpr_train(&m, &donor, 1, 0, NULL), "learn an image-retyped compute recipe");
    pwrec program = {.kind = VKA_PW_CS, .key = {25}};
    CHECK(!vkpr_guess(&m, &program, &guess, &votes), "a retyped compute program is known");
    program.key[0]++;
    CHECK(vkpr_guess(&m, &program, &guess, &votes) && guess.r.kind == VKA_PW_CS_IMAGE &&
          !memcmp(&guess.k, &donor.masks, sizeof donor.masks), "typed compute preserves both image masks");
    program.kind = VKA_PW_GFX;
    CHECK(!vkpr_guess(&m, &program, &guess, &votes), "a vertex stage cannot borrow a compute recipe");
    vkpr_free(&m);
}

int main(void) {
    test_last_seen_donor();
    test_most_frequent_fallback();
    test_merge_keeps_only_the_parts();
    test_tally_cap();
    test_known_programs();
    test_predicted_recipe();
    test_predicted_compute();
    test_progs_file();
    test_progs_bundled();
    test_store_format();
    test_declarations();
    if (g_fail) { printf("t_android_libsahead: %d failures\n", g_fail); return 1; }
    printf("t_android_libsahead: ok\n");
    return 0;
}
