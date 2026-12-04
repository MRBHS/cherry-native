// EVOLVED: 273 — libdmspvopt.so: SPIRV-Tools' optimizer with a C entry for the host (vka_shader.c vka_shader_cs_adapted, dlopen). It runs the pair of passes the
// build-host adaptation found for a compute module Qualcomm's compiler refuses (docs/reference/shaders.md "Valid compute SPIR-V rejected by Qualcomm's pipeline
// compiler": --redundancy-elimination then --simplify-instructions), validated for Vulkan 1.3 before and after. SPIRV-Tools is the NDK's copy (Apache-2.0).
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "spirv-tools/optimizer.hpp"

extern "C" __attribute__((visibility("default"))) int dm_spvopt_adapt(const uint32_t *in, size_t n, uint32_t **out, size_t *on) {
    if (!in || !n || !out || !on) return -1;
    *out = nullptr; *on = 0;
    spvtools::Optimizer opt(SPV_ENV_VULKAN_1_3);
    opt.SetMessageConsumer([](spv_message_level_t, const char *, const spv_position_t &, const char *) {});
    if (!opt.RegisterPassFromFlag("--redundancy-elimination") || !opt.RegisterPassFromFlag("--simplify-instructions")) return -2;
    spvtools::ValidatorOptions vo;
    spvtools::OptimizerOptions oo; oo.set_run_validator(true); oo.set_validator_options(vo);
    std::vector<uint32_t> res;
    if (!opt.Run(in, n, &res, oo)) return -3;
    uint32_t *w = static_cast<uint32_t *>(malloc(res.size() * 4));
    if (!w) return -4;
    memcpy(w, res.data(), res.size() * 4);
    *out = w; *on = res.size();
    return 0;
}
extern "C" __attribute__((visibility("default"))) void dm_spvopt_free(uint32_t *w) { free(w); }
