// EVOLVED: 273 — a compute pipeline the driver's compiler refuses (Qualcomm 891.11 / 891.14: Ocarina of Time's foliage compute d731a68214175cbc returned -13;
// docs/reference/shaders.md "Valid compute SPIR-V rejected by Qualcomm's pipeline compiler") is asked for again before it is given up: (1) with
// VK_PIPELINE_CREATE_DISABLE_OPTIMIZATION_BIT, (2) from the adapted module (SPIRV-Tools --redundancy-elimination --simplify-instructions on the phone, the pair
// the build-host adaptation found). A key every try refused goes into driver_faults, a list per driver and driver version kept in a file, so later runs do not send it
// again (the idea of Longshot's persistent driver fault list, GPL-3.0: reimplemented here, nothing copied). Deleting the file sends them again.
// Free of Vulkan: dm/host/tests/t_android_csretry.c checks it with a simulated compiler.
#pragma once
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { VKCR_BASE = 0, VKCR_NOOPT = 1, VKCR_ADAPTED = 2, VKCR_MODES = 3, VKCR_MAX = 512 };
static const char *const VKCR_MODE_NAMES[VKCR_MODES] = {"as built", "optimizer off", "adapted module"};

typedef struct { char path[512]; uint64_t keys[VKCR_MAX]; int n, loaded; } vkcr_faults;

// The list's file for a driver: <dir>/driver_faults-<driverID>-<version hex>.txt
static inline void vkcr_path(vkcr_faults *f, const char *dir, int driver_id, uint32_t version) {
    snprintf(f->path, sizeof f->path, "%s/driver_faults-%d-%08" PRIx32 ".txt", dir && *dir ? dir : ".", driver_id, version);
    f->n = 0; f->loaded = 0;
}
static inline int vkcr_has(const vkcr_faults *f, uint64_t key) { for (int i = 0; i < f->n; i++) if (f->keys[i] == key) return 1; return 0; }
// The file's keys (one hex key a line; anything else skipped); once
static inline void vkcr_load(vkcr_faults *f) {
    if (f->loaded) return;
    f->loaded = 1;
    FILE *fp = fopen(f->path, "r"); if (!fp) return;
    char line[64];
    while (f->n < VKCR_MAX && fgets(line, sizeof line, fp)) { unsigned long long k; if (sscanf(line, "%16llx", &k) == 1 && k && !vkcr_has(f, k)) f->keys[f->n++] = k; }
    fclose(fp);
}
static inline void vkcr_add(vkcr_faults *f, uint64_t key) {
    if (!key || vkcr_has(f, key) || f->n >= VKCR_MAX) return;
    f->keys[f->n++] = key;
    FILE *fp = fopen(f->path, "a"); if (fp) { fprintf(fp, "%016" PRIx64 "\n", key); fclose(fp); }
}

// One try: 0 made, else the driver's result. mode is VKCR_*; ctx is the caller's
typedef int (*vkcr_try_fn)(void *ctx, int mode);
// The tries in order; *mode the one that made it (or the last tried), *skipped 1 when the list already had the key (nothing sent). Returns the last result (0 made)
static inline int vkcr_run(vkcr_faults *f, uint64_t key, vkcr_try_fn t, void *ctx, int adapted_ok, int *mode, int *skipped) {
    vkcr_load(f);
    *skipped = 0; *mode = VKCR_BASE;
    if (vkcr_has(f, key)) { *skipped = 1; return -13; }
    int r = t(ctx, VKCR_BASE);
    if (!r) return 0;
    *mode = VKCR_NOOPT; r = t(ctx, VKCR_NOOPT);
    if (!r) return 0;
    if (adapted_ok) { *mode = VKCR_ADAPTED; r = t(ctx, VKCR_ADAPTED); if (!r) return 0; }
    vkcr_add(f, key);
    return r;
}
