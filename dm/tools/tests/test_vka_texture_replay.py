"""Exercise texture replay using host-controlled fence and descriptor operations."""
import subprocess
import tempfile
import unittest
from pathlib import Path


DM = Path(__file__).resolve().parents[2]


TEX = (DM / "gfx/vk_android/vka_tex.c").read_text()

def section(first, end):
    start = TEX.index(first)
    return TEX[start:TEX.index(end, start)]


def run_fixture(code, *sources, args=((),)):
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp) / "replay.c"
        source.write_text(code)
        exe = source.with_suffix("")
        subprocess.run(["cc", "-std=gnu11", "-Werror", "-fsanitize=address,undefined",
                        "-I", DM / "gfx/vk_android", "-I", DM / "gfx/nvn", "-I", DM / "gfx/nvn/include",
                        "-I", DM / "third_party/vulkan-headers/include",
                        source, *sources, "-o", exe], check=True)
        for argv in args:
            subprocess.run([exe, *argv], check=True)


class ReplayTextures(unittest.TestCase):
    def test_sampler_startup_policy(self):
        code = r"""
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan_core.h>
#include "nvn_obj.h"
static int switch_value, created;
#define VKA_ENV(name, def) switch_value
#define VRED_ONCE(...) ((void)0)
static struct { VkDevice dev; VkPhysicalDeviceProperties props; int minmax; } V;
static VkResult create(VkDevice d, const VkSamplerCreateInfo *ci, const VkAllocationCallbacks *a, VkSampler *s) {
    *s = (VkSampler)(uintptr_t)++created; return VK_SUCCESS;
}
static void destroy(VkDevice d, VkSampler s, const VkAllocationCallbacks *a) {}
static struct {
    PFN_vkCreateSampler vkCreateSampler;
    PFN_vkDestroySampler vkDestroySampler;
    PFN_vkUpdateDescriptorSets vkUpdateDescriptorSets;
} vk = {create, destroy, NULL};
static samp_par g_sreg[2];
static int *g_sdirty, g_nsd, g_sdcap;
static uint8_t *g_sdflag;
static uint32_t g_nsamp_slots;
"""
        code += section("typedef struct { samp_par p; VkSampler", "static VkSampler *g_sres")
        code += section("static VkSamplerAddressMode wrap(", "static VkComponentSwizzle")
        code += section("static void dirty(int **list, int *n, int *cap, uint8_t **flag, int nslots, int id) {",
                        "static void treg(")
        code += r"""
static int g_nsreg = 2;
static VkDescriptorSet g_set;
static VkSampler prepare(void) {
    enum { BATCH = 64 };
    VkWriteDescriptorSet w[BATCH]; VkDescriptorImageInfo ii[BATCH]; int nw = 0;
"""
        code += section("    for (int k = 0; k < g_nsd; k++)", "    if (nw) vk.vkUpdateDescriptorSets")
        code += r"""
    assert(nw <= 1 && (!nw || w[0].dstArrayElement == 1));
    return nw ? ii[0].sampler : VK_NULL_HANDLE;
}
"""
        code += section("void vka_bindless_init(void) {", "    if (!V.uab)") + "}\n"
        code += r"""
int main(int argc, char **argv) {
    switch_value = argc == 2;
    vka_bindless_init();
    switch_value = !switch_value;
    samp_par p = {0};
    V.props.limits.maxSamplerAllocationCount = 35;
    assert(!sampler_of(&p, 0));   // unresolved pair before bindless initialization
    g_nsamp_slots = 2;
    assert(sampler_of(&p, 0));
    g_sreg[1].lod_bias = 1;
    dirty(&g_sdirty, &g_nsd, &g_sdcap, &g_sdflag, 4096 * 4, 1);
    assert(prepare() == (VkSampler)(uintptr_t)2);
    g_sreg[1].lod_bias = 2;
    dirty(&g_sdirty, &g_nsd, &g_sdcap, &g_sdflag, 4096 * 4, 1);
    if (argc == 2) {
        assert(prepare() == (VkSampler)(uintptr_t)3);
        assert(sampler_of(&g_sreg[1], 0) == (VkSampler)(uintptr_t)3 && g_nsamp_legacy == 2);
        p.lod_bias = 3;
        assert(!sampler_of(&p, 1) && created == 3);
    } else {
        assert(!prepare() && created == 2);
    }
    assert(!prepare());
    free(g_samp); free(g_sdirty); free(g_sdflag);
}
"""
        run_fixture(code, args=((), ("expanded",)))

    def test_separate_sampler_formats(self):
        draw = (DM / "gfx/vk_android/vka_draw.c").read_text()
        start = draw.index("VkSampler vka_samp_view_rec(")
        stage = draw[start:draw.index("// Specialize the loop", start)]
        stage = stage[:stage.index("        case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:")] + stage[stage.index("        case VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER:"):]
        stage = stage[:stage.index("        case VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER:")] + stage[stage.index('        default: VRED_ONCE("descriptor type'):]
        code = r"""
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan_core.h>
#include "nvn_obj.h"
#include "vka_shlib.h"
#include "vka_bind.h"
typedef struct { uint64_t key; const vka_shlib *lib; const dmsh_vk_entry *e; } vka_shader;
typedef int vka_dstate, c0_at;
static struct { int null_desc, minmax, descriptor_join, replay_hot; } V;
static struct { int n; uint64_t ad[512]; uint8_t dim[512]; VkWriteDescriptorSet w[512];
                VkDescriptorBufferInfo bi[512]; VkDescriptorImageInfo ii[512]; } g_w;
static int g_prof, g_ps[6], g_skip_dev[1];
static pthread_mutex_t g_tmu = PTHREAD_MUTEX_INITIALIZER;
static _Atomic uint32_t *g_sver;
int vka_direct_pools = 1;
static int modules_read;
static const uint32_t module[] = {
    0x07230203, 0x10000, 0, 45, 0,
    4u<<16|71, 1, 33, 0,   4u<<16|71, 2, 33, 12,  // image array and scalar
    4u<<16|71, 3, 33, 13,  4u<<16|71, 4, 33, 14,  // sampler array and scalar
    4u<<16|71, 5, 33, 0,   4u<<16|71, 5, 34, 1,   // same binding number in the pool set
    4u<<16|71, 6, 33, 15,  4u<<16|71, 7, 33, 16,
    4u<<16|43, 20, 8, 1,
    5u<<16|65, 20, 22, 1, 30,  5u<<16|65, 20, 23, 3, 30,
    4u<<16|61, 20, 24, 22, 4u<<16|61, 20, 25, 23, 5u<<16|86, 20, 26, 24, 25,
    4u<<16|61, 20, 27, 2,  4u<<16|61, 20, 28, 4,  5u<<16|86, 20, 29, 27, 28,
    5u<<16|86, 20, 31, 24, 28,  // the scalar sampler can also sample any image array element
    5u<<16|65, 20, 32, 5, 30,   4u<<16|61, 20, 33, 32, 4u<<16|61, 20, 34, 6, 5u<<16|86, 20, 35, 33, 34,
    5u<<16|65, 20, 36, 1, 8,    4u<<16|61, 20, 37, 36, 4u<<16|61, 20, 38, 7, 5u<<16|86, 20, 39, 37, 38
};
const dmsh_vk_module *vka_shlib_module(const vka_shlib *l, const dmsh_vk_entry *e, int variant) {
    static dmsh_vk_module mod; return &mod;
}
uint32_t *vka_shlib_spirv(const vka_shlib *l, const dmsh_vk_module *m, size_t *bytes, char *err, size_t n) {
    uint32_t *w = malloc(sizeof module); memcpy(w, module, sizeof module);
    modules_read++; *bytes = sizeof module; return w;
}
#define SAMP_IDS 16384
#define VKA_ENV(name,def) (def)
#define VRED_ONCE(...) ((void)0)
#define VRED(...) ((void)0)
#define VLOGQ(...) ((void)0)
#define VKS_FEATURE 0
#define cntvct() 0
#define vka_img_samp_rec(...) 0
#define vka_tex_id_is_buffer(t) 0
#define vka_tbuf_image_view_format(...) VK_NULL_HANDLE
#define vka_tbuf_image_view(...) VK_NULL_HANDLE
#define vka_tex_sampled_view_rec(t,cb,dim,f) (*(f)=(VkFormat)(t),(VkImageView)(uintptr_t)1)
#define vka_tex_id_view_rec(...) ((VkImageView)(uintptr_t)1)
#define vka_tex_id_target(t) 0
#define vka_tex_id_can_cube(t) 0
#define vka_tex_id_desc(...) ((void)0)
#define class_note(...) ((void)0)
#define tex_peek(...) ((void)0)
#define placeholder(...) VK_NULL_HANDLE
#define placeholder_format(...) VK_FORMAT_UNDEFINED
#define LINEAR ((VkSampler)(uintptr_t)1)
#define NEAREST ((VkSampler)(uintptr_t)2)
#define vka_samp_id_rec(id) LINEAR
#define vka_samp_default() NEAREST
#define feats(f) ((f) == VK_FORMAT_R32_UINT ? 0u : VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)
static const samp_par *direct_sampler(int id) {
    static const samp_par p = {.minf=NVN_MIN_FILTER_LINEAR,.magf=NVN_MAG_FILTER_LINEAR}; return &p;
}
#define sampler_of(p, expanded) ((p)->magf == NVN_MAG_FILTER_LINEAR ? LINEAR : NEAREST)
"""
        code += section("VkSampler vka_samp_view_rec(", "// The format of the same texel size") + stage
        code += r"""
int main(void) {
    vka_res r[] = {
        {.desc=VK_DESCRIPTOR_TYPE_SAMPLER, .binding=13, .sid=1},
        {.desc=VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,.binding=0,.what=VKA_R_TEX,.tid=VK_FORMAT_R32_UINT},
        {.desc=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.binding=10,.what=VKA_R_TEX,.tid=VK_FORMAT_R8G8B8A8_UNORM,.sid=1},
        {.desc=VK_DESCRIPTOR_TYPE_SAMPLER,.binding=13,.elem=1,.sid=1},
        {.desc=VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,.binding=0,.elem=1,.what=VKA_R_TEX,.tid=VK_FORMAT_R8G8B8A8_UNORM},
        {.desc=VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,.binding=12,.what=VKA_R_TEX,.tid=VK_FORMAT_R8G8B8A8_UNORM},
        {.desc=VK_DESCRIPTOR_TYPE_SAMPLER,.binding=14,.sid=1},
        {.desc=VK_DESCRIPTOR_TYPE_SAMPLER,.binding=15,.sid=1},
        {.desc=VK_DESCRIPTOR_TYPE_SAMPLER,.binding=16,.sid=1}
    };
    dmsh_vk_entry entry = {0}; vka_shlib lib = {0}; vka_shader sh = {.e=&entry,.lib=&lib};
    vka_shader pool_shader = sh;
    int pool = 0;
#define WRITE(count, filter) do { g_w.n=0; assert(stage_write_descriptors(NULL, 1, pool ? &pool_shader : &sh, r, count, pool, NULL, filter)); } while (0)
    WRITE(3, 0); assert(g_w.ii[0].sampler == LINEAR);
    WRITE(3, 1); assert(g_w.ii[0].sampler == NEAREST && g_w.ii[2].sampler == LINEAR && !modules_read);
    WRITE(7, 1); assert(g_w.ii[0].sampler == NEAREST && g_w.ii[3].sampler == LINEAR && g_w.ii[6].sampler == NEAREST);
    r[4].tid = VK_FORMAT_R32_UINT; r[1].tid = VK_FORMAT_R8G8B8A8_UNORM;
    WRITE(7, 1); assert(g_w.ii[0].sampler == LINEAR && g_w.ii[3].sampler == NEAREST && g_w.ii[6].sampler == NEAREST);
    assert(modules_read == 1);
    pool = 1; WRITE(9, 1); assert(g_w.ii[7].sampler == LINEAR && g_w.ii[8].sampler == NEAREST);
    r[4].tid = VK_FORMAT_R8G8B8A8_UNORM; r[1].tid = VK_FORMAT_R32_UINT;
    WRITE(9, 1); assert(g_w.ii[0].sampler == NEAREST && g_w.ii[7].sampler == LINEAR && g_w.ii[8].sampler == LINEAR);
    assert(modules_read == 2);
}
"""
        run_fixture(code)

    def test_texture_copy_staging_allocation(self):
        hle = (DM / "gfx/nvn/hle_nvn.c").read_text()
        start = hle.index("int nvn_tex_mirror_t2t(")
        end = hle.index("\n}", start) + 2
        code = r"""
#include <assert.h>
#include <stdlib.h>
#include "nvn_obj.h"
#define malloc(n) NULL
#define nvn_deswizzle(...) (abort(), -1)
#define mirror_prepare(...) 0
#define write_region_bl(...) 0
"""
        code += hle[start:end]
        code += r"""
int main(void) {
    uint8_t src[64], dst[64];
    tex_t t = {.mem=src, .d={.target=NVN_TEXTURE_TARGET_2D, .format=NVN_FORMAT_RGBA8, .width=4, .height=4, .levels=1}};
    tex_t d = t; d.mem = dst;
    NVNcopyRegion r = {.width=4, .height=4, .depth=1};
    assert(nvn_tex_mirror_t2t(&t, 0, 0, &r, &d, 0, 0, &r) == -1);
}
"""
        run_fixture(code, DM / "gfx/nvn/nvn_tex.c")

    def test_buffer_image_numeric_class(self):
        tbuf = (DM / "gfx/vk_android/vka_tbuf.c").read_text()

        def part(first, end):
            start = tbuf.index(first)
            return tbuf[start:tbuf.index(end, start)]

        code = r"""
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <vulkan/vulkan_core.h>
#include "dmsh_abi_vk.h"
#define NIMG 2
#define vka_frame() 9u
#define tbuf_mode() 1
#define vka_tex_id_is_buffer(id) ((id) == 7)
#define vka_ub_overlaps(a,n) 0
static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
typedef struct { struct { VkFormat view; } f; int format; unsigned elems; uint64_t addr, bytes; } tb_t;
static tb_t tex = {{VK_FORMAT_R32_UINT}, 13, 16, 0x1000, 64};
static int tb_of(int id, tb_t *t) { *t = tex; return id == 7; }
"""
        code += part("typedef struct { uint64_t addr, bytes, last, copied_frame;", "static void destroy_img")
        code += part("static int shape(", "static timg *img_make")
        code += part("int vka_tbuf_pending(", "void vka_tbuf_refresh(")
        code += part("VkImageView vka_tbuf_image_view_format(", "VkImageView vka_tbuf_image_view(")
        code += r"""
int main(void) {
    int dims[] = {1, 1 | DMSH_VK_DIM_UINT, 1 | DMSH_VK_DIM_SINT};
    assert(vka_tbuf_pending(7, 1));
    g_i[0] = (timg){.addr=tex.addr, .bytes=tex.bytes, .elems=tex.elems, .format=tex.format,
                    .is2d=1, .copied_frame=vka_frame(), .v=(VkImageView)(uintptr_t)3};
    g_ni = 1;
    for (unsigned i = 0; i < sizeof dims / sizeof *dims; i++) {
        VkFormat fmt;
        assert(!vka_tbuf_pending(7, dims[i]));
        assert(vka_tbuf_image_view_format(7, dims[i], &fmt) == g_i[0].v && fmt == VK_FORMAT_R32_UINT);
    }
    assert(vka_tbuf_pending(7, 0));
    vka_tbuf_wrote(tex.addr + tex.bytes, 4); assert(!vka_tbuf_pending(7, 1));
    vka_tbuf_wrote(tex.addr + 4, 4); assert(vka_tbuf_pending(7, dims[1]));
    tex.format++; assert(!vka_tbuf_image_view_format(7, dims[1], NULL));
}
"""
        run_fixture(code)

    def test_rotating_direct_pools(self):
        code = r"""
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan_core.h>
#include "nvn_obj.h"
#include "vka_bind.h"
static pthread_mutex_t g_tmu = PTHREAD_MUTEX_INITIALIZER;
static int *g_tdirty, g_ntd, g_tdcap, *g_sdirty, g_nsd, g_sdcap;
static uint8_t *g_tdflag, *g_sdflag;
static _Atomic uint32_t *g_tver, *g_sver;
static _Atomic uint8_t *g_tisbuf;
static samp_par *g_sreg;
static VkSampler *g_sres;
static int g_nsreg, g_nsres;
#define nvn_pool_live(...) 1
#define VKA_ENV(k,d) vka_direct_pools
#define idlog_id(id) 0
#define idlog_watch(s) ((void)0)
#define VLOG(...) ((void)0)
#define VRED_ONCE(...) ((void)0)
"""
        code += section("typedef struct { tex_t t; view_t v; uint8_t has_v, img;", "static void mark_video_entries")
        code += section("static void dirty(int **list, int *n, int *cap, uint8_t **flag, int nslots, int id) {",
                        "void mtl_set_tex_pool_n")
        code += section("static int capture_id(", "int vka_cap_cpuw")
        hle = (DM / "gfx/nvn/hle_nvn.c").read_text()
        start = hle.index("static p_bind_handles *bind_handles(")
        code += r"""
#define __ANDROID__ 1
static p_bind_handles recorded;
static struct { int tex_base, samp_base; } pools = {TEX_IDS, SAMP_IDS};
#define CB(c) (&pools)
#define RECN(...) (&recorded)
#define LOG(...) ((void)0)
"""
        code += hle[start:hle.index("\n}", start) + 2]
        code += r"""
int main(void) {
    vka_bstate state = {0};
    dmsh_vk_entry shader = {.bind_count = 3};
    dmsh_vk_bind binds[] = {{.kind=DMSH_VK_KIND_TEX_C2A, .off=DMSH_C2_TEX, .skind=DMSH_VK_KIND_SAMP_C2A, .soff=DMSH_C2_SAMP},
                           {.kind=DMSH_VK_KIND_IMG}, {.kind=DMSH_VK_KIND_TEX, .skind=DMSH_VK_KIND_SAMP_TEX}};
    vka_res out[3];
    const uint32_t local = 7 | (2u << 20);
    uint64_t handle = (1ull << 32) | local;
    state.tex[1][0] = bind_handles(NULL, OP_BIND_TEX, 1, 0, 1, &handle)->h[0];
    assert(recorded.stage == (1 | VKA_LOCAL_STAGE) && state.tex[1][0] >> 32 == local);
    handle = 4u << 20; state.samp[1][0] = bind_handles(NULL, OP_BIND_SAMP, 1, 0, 1, &handle)->h[0];
    handle = 8; state.img[1][0] = bind_handles(NULL, OP_BIND_IMG, 1, 0, 1, &handle)->h[0];
    for (int pool = 0; pool < 3; pool++) {
        state.tex_base = pool * TEX_IDS;
        state.samp_base = pool * SAMP_IDS;
        tex_t texture = {.serial = 1u + pool}; texture.d.target = NVN_TEXTURE_TARGET_BUFFER;
        samp_par sampler = {.lod_bias = 1 + pool};
        mtl_reg_tex(state.tex_base + 7, &texture, NULL);
        mtl_reg_samp(state.samp_base + 6, &sampler);
        assert(vka_walk(&state, 1, &shader, binds, 0, 0, NULL, NULL, out, 3, NULL, NULL, 0) == 3);
        assert(out[0].tid == state.tex_base + 7 && out[0].sid == state.samp_base + 6);
        assert(out[1].tid == state.tex_base + 8 && out[2].tid == out[0].tid && out[2].sid == state.samp_base + 2);
        assert(vka_tex_id_is_buffer(out[0].tid) && direct_texture(out[0].tid)->t.serial == texture.serial);
        assert(direct_sampler(out[0].sid)->lod_bias == sampler.lod_bias);
        assert(g_high_tex.count == pool && g_high_samp.count == pool && g_ntreg == 1024 && g_nsreg == 256);
    }
    uint8_t driver[DMSH_DRV_SIZE]; uint32_t word;
    vka_drv_fill(&state, 1, 2, 1, driver); memcpy(&word, driver + DMSH_C2_TEX, sizeof word); assert(word == local);
    assert(!direct_texture(3 * TEX_IDS + 7) && !direct_sampler(3 * SAMP_IDS + 6));
    assert(g_high_tex.count == 2 && g_high_samp.count == 2);
    int actual, n; uint8_t hv, img; tex_t t; view_t v; samp_par sp;
    assert(vka_cap_treg(1, REG_PAGE + 7, &actual, &t, &v, &hv, &img, &n) && actual == 2 * TEX_IDS + 7 && n == 2 * REG_PAGE && t.serial == 3);
    assert(vka_cap_sreg(1, REG_PAGE + 6, &actual, &sp, &n) && actual == 2 * SAMP_IDS + 6 && n == 2 * REG_PAGE && sp.lod_bias == 3);
    actual = 2 * TEX_IDS + 7; t.serial = 4; mtl_reg_tex(actual, &t, NULL);
    assert(direct_texture(actual)->t.serial == 4 && g_high_tex.count == 2);
    vka_direct_pools = 0;
    assert(vka_walk(&state, 1, &shader, binds, 0, 0, NULL, NULL, out, 3, NULL, NULL, 0) == 3);
    assert(out[0].tid == 7 && out[0].sid == 7 && out[1].tid == 8);
    assert(!direct_texture(actual) && !direct_sampler(2 * SAMP_IDS + 6));
    vka_direct_pools = 1; assert(direct_texture(actual)->t.serial == 4);
    state.tex[1][0] = local; state.samp[1][0] = 4u << 20;
    assert(vka_walk(&state, 1, &shader, binds, 0, 0, NULL, NULL, out, 3, NULL, NULL, 0) == 3);
    assert(out[0].tid == 7 && out[0].sid == 6);
}
"""
        run_fixture(code, DM / "gfx/vk_android/vka_bind.c")


if __name__ == "__main__":
    unittest.main()
