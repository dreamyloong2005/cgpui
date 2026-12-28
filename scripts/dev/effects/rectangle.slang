// S1 transport: the existing 8-byte vertex push range plus per-quad attributes.
// No resource bindings or large fragment push constants.
struct PushConstants { float2 framebuffer_size; };
[[vk::push_constant]] ConstantBuffer<PushConstants> push_constants;

struct EffectInput {
    float2 uv;
    float2 logical_size;
    float dpi;
    float time;
};
struct EffectParams { float4 v[8]; };
struct Vertex {
    [[vk::location(0)]] float2 position : POSITION;
    [[vk::location(1)]] float2 uv : LOCAL;
    [[vk::location(2)]] float4 info : INFO;
    [[vk::location(3)]] float opacity : OPACITY;
    [[vk::location(4)]] float4 slots[8] : PARAM0;
};
struct Varyings {
    float4 position : SV_Position;
    [[vk::location(0)]] float2 uv : LOCAL;
    [[vk::location(1)]] nointerpolation float4 info : INFO;
    [[vk::location(2)]] nointerpolation float opacity : OPACITY;
    [[vk::location(3)]] nointerpolation float4 slots[8] : PARAM0;
};

[shader("vertex")]
Varyings vertex_main(Vertex v) {
    float2 clip = 2.0 * v.position / max(push_constants.framebuffer_size, float2(1.0)) - 1.0;
#if CGPUI_CLIP_Y_UP
    clip.y = -clip.y;
#endif
    Varyings output;
    output.position = float4(clip, 0, 1);
    output.uv = v.uv;
    output.info = v.info;
    output.opacity = v.opacity;
    output.slots = v.slots;
    return output;
}

#include "user_effect.slang"

[shader("fragment")]
float4 fragment_main(Varyings input) : SV_Target0 {
    EffectInput i = {input.uv, input.info.xy, input.info.z, input.info.w};
    EffectParams params;
    params.v = input.slots;
    float4 color = effect(i, params);
    return float4(color.rgb, saturate(color.a) * input.opacity);
}
