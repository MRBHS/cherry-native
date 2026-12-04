// EVOLVED: 273 — §13.4, the memory arbiter (vka_memarb.h): the pools' one registry, the [mem] budget line every 600 presents, and the give-back in order at 90 % / 97 %
// with a hysteresis of 60 calm readings. A reading every 30 presents (vka_present.c): the device budget of the local heap (VK_EXT_memory_budget), else the system's
// (MemTotal / MemAvailable). DM_VK_MEM_ARBITER=0 (restart) logs the line and gives nothing back
#if defined(__ANDROID__)
#include "vka.h"
#include "vka_memarb.h"
#include <fcntl.h>
#include <unistd.h>

uint64_t vka_tex_mem_nolock(int *n); uint64_t vka_scratch_bytes(uint32_t *blocks); uint64_t vka_mem_placed_nolock(void); uint64_t vks_bytes_nolock(void);
uint64_t vka_scratch_giveback(void);            // vka_dev.c: idle scratch blocks freed, bytes
uint64_t vka_tex_arbiter(int act);               // vka_tex.c: the image cache pressed (VKMA_BLOCKS) and dead render targets released now (VKMA_DEAD_RT), bytes

typedef struct { const char *name; uint64_t (*bytes)(void); } vkma_pool;
static uint64_t p_img(void) { int n; return vka_tex_mem_nolock(&n); }
static uint64_t p_scr(void) { return vka_scratch_bytes(NULL); }
static uint64_t p_placed(void) { return vka_mem_placed_nolock(); }
static uint64_t p_sparse(void) { return vks_bytes_nolock(); }
static const vkma_pool g_pools[] = {{"images", p_img}, {"scratch", p_scr}, {"placed guest memory", p_placed}, {"sparse tiles", p_sparse}};   // the registry

static vkma g_ma; static uint64_t g_ma_n, g_ma_back[3], g_ma_acts;
static int budget_read(uint64_t *budget, uint64_t *usage, const char **src) {
    static PFN_vkGetPhysicalDeviceMemoryProperties2 gmp2;
    uint32_t heap = V.local_type < V.memp.memoryTypeCount ? V.memp.memoryTypes[V.local_type].heapIndex : 0;
    if (V.mem_budget && !gmp2) gmp2 = (PFN_vkGetPhysicalDeviceMemoryProperties2)vk.vkGetInstanceProcAddr(V.inst, "vkGetPhysicalDeviceMemoryProperties2");
    if (V.mem_budget && gmp2 && heap < VK_MAX_MEMORY_HEAPS) {
        VkPhysicalDeviceMemoryBudgetPropertiesEXT bp = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
        VkPhysicalDeviceMemoryProperties2 mp = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2, .pNext = &bp};
        gmp2(V.pd, &mp); *budget = bp.heapBudget[heap]; *usage = bp.heapUsage[heap]; *src = "device heap";
        if (*budget) return 1;
    }
    int fd = open("/proc/meminfo", O_RDONLY | O_CLOEXEC); if (fd < 0) return 0;
    char b[2048]; ssize_t n = read(fd, b, sizeof b - 1); close(fd); if (n <= 0) return 0; b[n] = 0;
    const char *t = strstr(b, "MemTotal:"), *a = strstr(b, "MemAvailable:"); if (!t || !a) return 0;
    uint64_t total = strtoull(t + 9, NULL, 10) << 10, avail = strtoull(a + 13, NULL, 10) << 10;
    *budget = total; *usage = total > avail ? total - avail : 0; *src = "system memory"; return 1;
}
void vka_memarb_present(void) {
    static int on = -1; if (on < 0) on = VKA_ENV("DM_VK_MEM_ARBITER", 1) != 0;
    uint64_t n = ++g_ma_n;
    if (n % 30 && n % 600) return;
    uint64_t budget = 0, usage = 0; const char *src = "none";
    if (!budget_read(&budget, &usage, &src)) return;
    if (!(n % 30) && on) {
        static int was; int act = vkma_step(&g_ma, usage, budget);
        if (!act && was) vka_tex_arbiter(0);   // calm for 60 readings: the image cache's own target again
        was = act;
        if (act) {
            g_ma_acts++;
            if (act & VKMA_STAGING) g_ma_back[0] += vka_scratch_giveback();
            if (act & (VKMA_BLOCKS | VKMA_DEAD_RT)) { uint64_t b = vka_tex_arbiter(act); g_ma_back[act & VKMA_DEAD_RT ? 2 : 1] += b; }
        }
    }
    if (!(n % 600)) {
        char pl[400]; size_t o = 0;
        for (size_t i = 0; i < sizeof g_pools / sizeof *g_pools && o < sizeof pl; i++) o += (size_t)snprintf(pl + o, sizeof pl - o, "%s%s %.0f MiB", i ? ", " : "", g_pools[i].name, g_pools[i].bytes() / 1048576.0);
        VLOG("[mem] budget %.0f MiB (%s), usage %.0f MiB (%.1f%%); pools: %s; arbiter %s, level %d (%s), calm %d/%d; given back: idle staging %.0f MiB, free blocks %.0f MiB, dead render targets %.0f MiB in %llu readings",
             budget / 1048576.0, src, usage / 1048576.0, budget ? usage * 100.0 / budget : 0, pl, on ? "on" : "off (DM_VK_MEM_ARBITER=0)", g_ma.level,
             g_ma.level == 2 ? "past 97%" : g_ma.level == 1 ? "past 90%" : "calm", g_ma.calm, VKMA_CALM, g_ma_back[0] / 1048576.0, g_ma_back[1] / 1048576.0, g_ma_back[2] / 1048576.0, (unsigned long long)g_ma_acts);
    }
}
#endif
