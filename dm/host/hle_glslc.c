// GLSLC at run time. Fire Emblem: Three Houses (KTGL, SDK 6.5.0) compiles 9 built-in GLSL shaders at boot with the game's own runtime compiler (subsdk0, glslcCompile called through a function
// table from main+0x9c89f8; the sources are plain strings in main, e.g. "in vec3 ktglPosition0; …"). Their outputs are in no game file, and shaders are translated offline only, so the
// outputs are captured during a preparation boot: DM_GLSLC_CAPTURE=<dir> writes every successful compile's GLSLC output (magic 0x19866891, the whole output's length at +0x44) to
// <dir>/<FNV-1a of the output>.glslc. shader_split.py reads that folder like any other source of GLSLC outputs (the NSP script makes it for a game whose main holds GLSL sources and imports glslcCompile).
// The compile object's first word points at its last results {GLSLCcompilationStatus *, GLSLCoutput *}; the status has "success" at +0xc and "allocation error" at +0xd, which is what the
// game itself reads after the call (main+0x9c8a04)
#include "hle.h"
#include <sys/stat.h>
#include <unistd.h>

static const char *capture_dir;
static uint8_t (*orig_compile)(void *);
static void compile_init(void) {
    orig_compile = guest_sym("glslcCompile");
    if (!orig_compile) die("glslcCompile missing");
    capture_dir = getenv("DM_GLSLC_CAPTURE");
    if (capture_dir && *capture_dir) mkdir(capture_dir, 0755);
    else capture_dir = NULL;
}

static int matches_snapshot(const char *path, const uint8_t *out, uint32_t n) {
    struct stat st;
    if (stat(path, &st) || !S_ISREG(st.st_mode) || st.st_size != n) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t buf[512];
    while (n) {
        size_t chunk = n < sizeof buf ? n : sizeof buf;
        if (fread(buf, 1, chunk, f) != chunk || memcmp(buf, out, chunk)) break;
        n -= chunk;
        out += chunk;
    }
    int same = !n && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    return same;
}

static void publish(const uint8_t *out, uint32_t n) {
    uint64_t h = 0xcbf29ce484222325ull; for (uint32_t i = 0; i < n; i++) h = (h ^ out[i]) * 0x100000001b3ull;
    char path[1024], tmp[1040];
    if (snprintf(path, sizeof path, "%s/%016llx.glslc", capture_dir, (unsigned long long)h) >= (int)sizeof path) {
        LOG("[RED] glslc: capture path too long"); return;
    }
    if (matches_snapshot(path, out, n)) return;
    // The boot may be stopped between any two writes. Only complete outputs have the suffix the splitter reads.
    snprintf(tmp, sizeof tmp, "%s.XXXXXX", path);
    int fd = mkstemp(tmp);
    if (fd < 0) { LOG("[RED] glslc: cannot create %s: %s", tmp, strerror(errno)); return; }
    FILE *f = fdopen(fd, "wb");
    int ok = f && fwrite(out, 1, n, f) == n;
    if (f) { if (fclose(f)) ok = 0; } else close(fd);
    if (!ok || rename(tmp, path)) { LOG("[RED] glslc: cannot publish %s", path); unlink(tmp); return; }
    LOG("glslc: saved a run-time compile output %s (%u bytes)", path, n);
}

static void capture(const void *obj, uintptr_t caller_sp) {
    dm_guest_local_memory thread = dm_guest_local;
    thread.caller_sp = caller_sp;
    uint64_t results, pair[2];
    uint8_t status[14];
    uint32_t header[0x48 / 4];
    if (dm_guest_copy_checked((uintptr_t)obj, &results, sizeof results, 0, &thread) ||
        dm_guest_copy_checked(results, pair, sizeof pair, 0, &thread) ||
        dm_guest_copy_checked(pair[0], status, sizeof status, 0, &thread) || !status[12] || status[13] ||
        dm_guest_copy_checked(pair[1], header, sizeof header, 0, &thread)) return;
    uint32_t n = header[0x44 / 4];
    if (header[0] != 0x19866891 || n < sizeof header || n > (64u << 20)) {
        LOG("[RED] glslc: unknown output header (magic %#x length %#x), not saved", header[0], n);
        return;
    }
    uint32_t *snapshot = malloc(n);
    if (!snapshot) return;
    if (!dm_guest_copy_checked(pair[1], snapshot, n, 0, &thread) &&
        snapshot[0] == header[0] && snapshot[0x44 / 4] == n)
        publish((const uint8_t *)snapshot, n);
    free(snapshot);
}

// The GPU code version the game's own GLSLC writes (glslcGetVersion returns GLSLCversion {apiMajor, apiMinor, gpuCodeVersionMajor, gpuCodeVersionMinor, package, …}, 0x34 bytes, through x8),
// 0 when the game carries no GLSLC. nvnDeviceGetInteger reports at least this as the driver's newest supported GPU code version (hle_nvn.c): a game's driver, in the same SDK, runs that code
int dm_glslc_gpu_code(int *major, int *minor) {
    static int v[2] = {-1, -1};
    if (v[0] < 0) {
        typedef struct { uint32_t w[16]; } glslc_version_t;
        glslc_version_t (*get)(void) = (glslc_version_t (*)(void))guest_sym("glslcGetVersion");
        v[0] = v[1] = 0;
        if (get) { glslc_version_t r = get(); v[0] = (int)r.w[2]; v[1] = (int)r.w[3]; LOGQ(hle, "glslc: GLSLC API %u.%u, GPU code version %d.%d", r.w[0], r.w[1], v[0], v[1]); }
    }
    *major = v[0]; *minor = v[1];
    return v[0] > 0;
}

HLE_FORCE("glslcCompile", "record the game's compiler output for offline translation", uint8_t, h_glslc_Compile, void *obj) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, compile_init);
    uint8_t ok = orig_compile(obj);
    if (ok && capture_dir) capture(obj, (uintptr_t)__builtin_dwarf_cfa());
    return ok;
}
