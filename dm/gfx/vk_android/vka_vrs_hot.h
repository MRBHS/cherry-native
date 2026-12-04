// EVOLVED: 272 — the per-pipeline fragment shading rate of Ocarina of Time (DM_VK_OOT_HOTPASS_VRS, DM_VK_VRS_PATH=erick). The idea and the fragment shader keys are
// erickmendes22/Swap2-Native@dbdc11c's GPU profiling of v131072 (vka_pso.c there): 12 scene keys taken at 2x1 and 2x2, and 5 more costly HDR scene keys at 2x2 only.
// The keys name the game's own shaders (a hash of their binaries), not a translated library, so they hold across shader ABIs. Reimplemented here; no code copied.
// Free of Vulkan: t_android_vrs_hot.c checks it.
#pragma once
#include <stdint.h>
#include <string.h>

static const uint64_t VKA_VRS_HOT_SCENE[] = {
    0x185d371b6c9475b2ull, 0x09bdc3e13d9f2461ull, 0x00ce4088af2c8e12ull, 0xa566b7687b712ff3ull, 0x8ea627c8ef169ee1ull, 0x1e4d2630d24846d0ull,
    0x5ad65c0eefd09c7full, 0x264e6e6de176460aull, 0xedce918b7374c89bull, 0xfb29c58b3fab8e7bull, 0xf48e795040c5dc9aull, 0x80d2f2ff9f9882b8ull,
};
static const uint64_t VKA_VRS_HOT_HDR[] = {   // 2x2 only, and only on a single-colour scene target with depth (vka_pso.c)
    0x8b13ac32679a0a3eull, 0x19f99e925937b038ull, 0x35a02875e7820e9aull, 0x5a29269e72ac52aaull, 0xe55bcc53f003046aull,
};

static inline int vka_vrs_space(char c) { return c == ' ' || c == ',' || c == ';' || c == '\t'; }

// A key in the DM_VK_VRS_EXCLUDE_FS list (hex keys, ',' ';' or spaces between them)
static inline int vka_vrs_excluded(const char *list, uint64_t key) {
    for (const char *p = list; p && *p;) {
        while (vka_vrs_space(*p)) p++;
        if (!*p) break;
        uint64_t v = 0; int n = 0;
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) p += 2;
        for (; *p && !vka_vrs_space(*p); p++, n++) {
            char c = *p; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) { n = 0; while (*p && !vka_vrs_space(*p)) p++; break; }
            v = v << 4 | (uint64_t)d;
        }
        if (n && v == key) return 1;
    }
    return 0;
}

// The rate a fragment shader gets: 0 none, else the profile (1: 2x1 table, 2: both tables at 2x2). hdr_ok: the target is the single-colour scene target with depth
static inline int vka_vrs_hot(uint64_t fs, int profile, int hdr_ok) {
    if (profile <= 0 || !fs) return 0;
    for (size_t i = 0; i < sizeof VKA_VRS_HOT_SCENE / sizeof *VKA_VRS_HOT_SCENE; i++) if (VKA_VRS_HOT_SCENE[i] == fs) return 1;
    if (profile >= 2 && hdr_ok) for (size_t i = 0; i < sizeof VKA_VRS_HOT_HDR / sizeof *VKA_VRS_HOT_HDR; i++) if (VKA_VRS_HOT_HDR[i] == fs) return 1;
    return 0;
}
