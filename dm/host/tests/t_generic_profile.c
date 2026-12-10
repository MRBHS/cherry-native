// Exercise the shared host's real parser with synthetic pack metadata, without JNI or game assets.
#include "../../../android/host/generic/generic_profile.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TITLE "0400ABCD12340000"
#define MAIN "11111111111111111111111111111111"
#define SUB  "22222222222222222222222222222222"
#define SDK  "33333333333333333333333333333333"
#define MODS "main subsdk8 sdk"
#define IDS "main=" MAIN "\tsubsdk8=" SUB "\tsdk=" SDK
#define BUILD "v65536\t" IDS

static const char *title = TITLE;
static const char *path;
static struct generic_profile p;

static void fixture(const char *mods, const char *reserve, const char *pool, const char *sys, const char *extra) {
    FILE *f = fopen(path, "wb");
    assert(f);
    fprintf(f, "provisional\t1\ngraphics\tnvn\ntitle_id\t%s\nprogram_id\t%s\n"
               "build\tv65536\t1.2.0\t" IDS "\r\nmodules\t%s\n"
               "mem_reserve\t%s\nmem_alias\t0x1000000000\nmem_stack\t0x10000000\n"
               "app_pool\t%s\nsys_resource\t%s\n%s", title, title, mods, reserve, pool, sys, extra);
    assert(!fclose(f));
}

static const char *read_profile(void) { return generic_profile_read(&p, path, title, MODS, BUILD); }

int main(void) {
    char name[] = "/tmp/nxprofile_XXXXXX";
    int fd = mkstemp(name);
    assert(fd >= 0);
    close(fd);
    path = name;
    const char *reserve = "0x1028000000", *pool = "0x240000000";

    fixture(MODS, reserve, pool, "0", "");
    assert(!read_profile());
    assert(p.nmodules == 3 && !strcmp(p.modules[1], "subsdk8") && !strcmp(p.builds[1], SUB));
    assert(!strcmp(p.display, "1.2.0") && !strcmp(p.title_id, TITLE));
    assert(p.program_id == UINT64_C(0x0400ABCD12340000) && p.used == (UINT64_C(64) << 20));
    assert(p.reserve == UINT64_C(0x1028000000) && p.pool == UINT64_C(0x240000000));
    assert(!p.sys_resource && p.console == 1);
    assert(generic_profile_read(&p, path, "0400EEEE00000000", MODS, BUILD));
    assert(generic_profile_read(&p, path, TITLE, "main sdk", BUILD));
    assert(generic_profile_read(&p, path, TITLE, MODS, "v0\t" IDS));
    assert(generic_profile_read(&p, path, TITLE, MODS, "v65536\tmain=" SUB));
    fixture(MODS, reserve, pool, "0x2000000", "op_mode\thandheld\nmem_used\t83886080\n");
    assert(!read_profile() && p.used == 83886080 && !p.console && p.sys_resource == 0x2000000);
    fixture(MODS, reserve, pool, "0", "program_id\t" TITLE "\n");
    assert(read_profile());
    fixture(MODS, "184467440737095516160", pool, "0", "");
    assert(read_profile());
    fixture(MODS, "0x1000000000", pool, "0", ""); // no room after the alias region
    assert(read_profile());
    fixture(MODS, reserve, pool, "0x100000000", "");
    assert(read_profile());
    fixture(MODS, reserve, "-1", "0", "");
    assert(read_profile());
    fixture(MODS, reserve, pool, "0", "mem_used\t0x240000000\n");
    assert(read_profile());
    fixture(MODS, "0x1028000001", pool, "0", "");
    assert(read_profile());
    const char *bad[] = {"main ../sdk", "main sdk sdk", "main subsdk8 subsdk1 sdk", "main main", "rtld main"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        fixture(bad[i], reserve, pool, "0", "");
        assert(generic_profile_read(&p, path, TITLE, bad[i], BUILD));
    }
    assert(p.used == 83886080 && !p.console); // failed loads preserve the prior configuration
    title = "0100ABCD12340000";
    fixture(MODS, reserve, "0xCD500000", "0", "");
    assert(!read_profile() && p.program_id == UINT64_C(0x0100ABCD12340000) && p.pool == UINT64_C(0xCD500000));
    title = "0200ABCD12340000";
    fixture(MODS, reserve, pool, "0", "");
    assert(read_profile());
    title = TITLE;
    unlink(path);
    assert(read_profile());
    puts("t_generic_profile: ok");
}
