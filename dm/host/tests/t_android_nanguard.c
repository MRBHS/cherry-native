// EVOLVED: 273 — DM_VK_NAN_GUARD: (1) the game half (vka_nanguard.h) on a hand-made pixel shader storing a vec4 and an int into outputs: the float store gets the
// IsNan / IsInf / LogicalOr / Select guard against a null, the int store none, the bound grows; spirv-val (when on the PATH) accepts the result. (2) the upscaler half
// (fsr/ndsr_out.h ndsr_finite) as C, on a synthetic picture with a 3x3 black-and-white ring through RCAS's limiters as AMD wrote them (exact reciprocals: 0 * inf = NaN
// on such a ring): unguarded the ring's centre is NaN, guarded every texel is finite and within [0, 65000]
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../gfx/vk_android/vka_nanguard.h"

static uint32_t W[256]; static size_t N;
static void op(uint32_t code, int n, ...) { __builtin_va_list a; __builtin_va_start(a, n); W[N++] = (uint32_t)(n + 1) << 16 | code; for (int i = 0; i < n; i++) W[N++] = __builtin_va_arg(a, uint32_t); __builtin_va_end(a); }

static float ndsr_finite(float c, float lo) { if (isnan(c) || isinf(c)) c = 0; return c < lo ? lo : c > 65000.0f ? 65000.0f : c; }
// RCAS's lobe limiter as AMD's FsrRcasF writes it, on one channel: hit min / max over the cross, exact reciprocals
static float rcas_center(const float r[3][3], int guard) {
    float b = r[0][1], d = r[1][0], e = r[1][1], f = r[1][2], h = r[2][1];
    float mn4 = fminf(fminf(b, d), fminf(f, h)), mx4 = fmaxf(fmaxf(b, d), fmaxf(f, h));
    float hitMin = fminf(mn4, e) * (1.0f / (4.0f * mx4)), hitMax = (1.0f - fmaxf(mx4, e)) * (1.0f / (4.0f * mn4 - 4.0f));
    float lobe = fmaxf(-hitMin, hitMax);   // C's fmaxf drops one NaN operand; Qualcomm's FMax returned it: model that
    if (isnan(hitMin) || isnan(hitMax)) lobe = NAN;
    lobe = lobe < -0.1875f ? -0.1875f : lobe > 0.0f ? 0.0f : lobe;
    float out = (lobe * (b + d + f + h) + e) / (4.0f * lobe + 1.0f);
    return guard ? ndsr_finite(out, 0.0f) : out;
}

int main(void) {
    // ---- the game half
    enum { GLSL = 1, VOID = 2, FN = 3, FLOAT = 4, V4 = 5, PV4 = 6, OUT0 = 7, INT = 8, PI = 9, OUT1 = 10, MAIN = 11, LBL = 12, C1 = 13, VAL = 14, CI = 15, BOUND = 16 };
    N = 0; W[N++] = 0x07230203; W[N++] = 0x00010300; W[N++] = 0; W[N++] = BOUND; W[N++] = 0;
    op(17, 1, 1);                         // OpCapability Shader
    op(14, 2, 0, 1);                      // OpMemoryModel Logical GLSL450
    op(15, 6, 4, MAIN, 0x6e69616d, 0, OUT0, OUT1);   // OpEntryPoint Fragment %main "main" %out0 %out1
    op(16, 2, MAIN, 7);                   // OpExecutionMode OriginUpperLeft
    op(71, 3, OUT0, 30, 0);               // OpDecorate %out0 Location 0
    op(71, 3, OUT1, 30, 1);
    op(19, 1, VOID); op(33, 2, FN, VOID); op(22, 2, FLOAT, 32); op(23, 3, V4, FLOAT, 4); op(32, 3, PV4, 3, V4);
    op(21, 3, INT, 32, 1); op(32, 3, PI, 3, INT);
    op(59, 3, PV4, OUT0, 3); op(59, 3, PI, OUT1, 3);
    op(43, 3, FLOAT, C1, 0x3f800000); op(43, 3, INT, CI, 7);
    op(44, 6, V4, VAL, C1, C1, C1, C1);    // OpConstantComposite
    op(54, 4, VOID, MAIN, 0, FN); op(248, 1, LBL);
    op(62, 2, OUT0, VAL);                 // the float store: guarded
    op(62, 2, OUT1, CI);                  // the int store: as it is
    op(253, 0); op(56, 0);
    size_t on; int g; uint32_t *o = vka_nanguard(W, N, &on, &g);
    assert(o && g == 1 && o[3] > BOUND && on > N);
    int isn = 0, isi = 0, sel = 0, stores = 0, nulls = 0;
    for (size_t i = 5; i < on;) { uint32_t len = o[i] >> 16, c = o[i] & 0xffff; isn += c == 156; isi += c == 157; sel += c == 169; stores += c == 62; nulls += c == 46; assert(len); i += len; }
    assert(isn == 1 && isi == 1 && sel == 1 && stores == 2 && nulls == 1);
    FILE *f = fopen("/tmp/nanguard.spv", "wb"); fwrite(o, 4, on, f); fclose(f);
    if (!system("command -v spirv-val >/dev/null 2>&1")) assert(!system("spirv-val --target-env vulkan1.1 /tmp/nanguard.spv"));
    free(o);
    // a shader with no float output: nothing to do
    N = 0; W[N++] = 0x07230203; W[N++] = 0x00010300; W[N++] = 0; W[N++] = BOUND; W[N++] = 0; op(54, 4, VOID, MAIN, 0, FN);
    assert(!vka_nanguard(W, N, &on, &g) && g == 0);

    // ---- the upscaler half on a 3x3 black-and-white ring
    float ring[3][3] = {{1, 0, 1}, {0, 1, 0}, {1, 0, 1}};   // the cross all black around a white centre: mn4 = 0, mx4 = 0 -> 0 * inf
    float raw = rcas_center(ring, 0), safe = rcas_center(ring, 1);
    assert(!isfinite(raw) && isfinite(safe) && safe >= 0 && safe <= 65000);
    float white[3][3] = {{1, 1, 1}, {1, 1, 1}, {1, 1, 1}};   // mn4 = 1: (1 - 1) * 1/0
    assert(!isfinite(rcas_center(white, 0)) && isfinite(rcas_center(white, 1)));
    assert(ndsr_finite(INFINITY, 0) == 0 && ndsr_finite(1e9f, 0) == 65000.0f && ndsr_finite(-3, 0) == 0 && ndsr_finite(-3, -65000) == -3);
    printf("t_android_nanguard: float output guarded (IsNan, IsInf, Select), int output left, 3x3 ring NaN without the guard and finite with it: ok\n");
    return 0;
}
