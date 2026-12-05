#version 450
// 324: FXAA at the present (DM_VK_PRESENT_FXAA): the window texture's crop drawn into the swapchain's letterbox in one pass, with the SGSR present pass's interface
// (vka_present.c sgsr_copy: fsr.vert's covering triangle, the same push constants). A small luma-edge FXAA written for Cherry Native: it finds the local edge
// direction from the four diagonal neighbours' luma and blends along it, the bilinear sample doing the upscale; cheap enough for Adreno 6xx and Mali.
layout(set = 0, binding = 0) uniform mediump sampler2D ps0;
layout(push_constant) uniform P {
    ivec4 m; ivec2 t;
    highp vec2 size;
    highp vec4 uv;
    highp vec4 ViewportInfo;  // 1 / texture width, 1 / texture height, texture width, texture height
} pc;
layout(location = 0) out vec4 o;
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main() {
    ivec2 q = ivec2(gl_FragCoord.xy);
    highp vec2 lp = vec2(q.x * pc.m.xy + q.y * pc.m.zw + pc.t) + 0.5;
    highp vec2 uv = pc.uv.xy + (lp / pc.size) * pc.uv.zw;
    highp vec2 px = abs(pc.ViewportInfo.xy);
    vec3 cM  = textureLod(ps0, uv, 0.0).rgb;
    float lNW = luma(textureLod(ps0, uv + vec2(-1.0, -1.0) * px, 0.0).rgb);
    float lNE = luma(textureLod(ps0, uv + vec2( 1.0, -1.0) * px, 0.0).rgb);
    float lSW = luma(textureLod(ps0, uv + vec2(-1.0,  1.0) * px, 0.0).rgb);
    float lSE = luma(textureLod(ps0, uv + vec2( 1.0,  1.0) * px, 0.0).rgb);
    float lM = luma(cM);
    float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
    float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
    if (lMax - lMin < max(0.0312, lMax * 0.125)) { o = vec4(cM, 1.0); return; }   // no edge here: the plain sample
    vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)), ((lNW + lSW) - (lNE + lSE)));
    float reduce = max((lNW + lNE + lSW + lSE) * 0.03125, 1.0 / 128.0);
    float rcpMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + reduce);
    dir = clamp(dir * rcpMin, vec2(-8.0), vec2(8.0)) * px;
    vec3 a = 0.5 * (textureLod(ps0, uv + dir * (1.0 / 3.0 - 0.5), 0.0).rgb + textureLod(ps0, uv + dir * (2.0 / 3.0 - 0.5), 0.0).rgb);
    vec3 b = a * 0.5 + 0.25 * (textureLod(ps0, uv + dir * -0.5, 0.0).rgb + textureLod(ps0, uv + dir * 0.5, 0.0).rgb);
    float lB = luma(b);
    o = vec4((lB < lMin || lB > lMax) ? a : b, 1.0);
}