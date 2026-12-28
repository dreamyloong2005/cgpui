// S1 shares EffectGeometry with DX12 and Vulkan. Metal receives six
// position/uv records in draw order and one constant block per rectangle.
struct EffectInput {
    float2 uv;
    float2 logical_size;
    float dpi;
    float time;
};
struct EffectParams { float4 v[8]; };
struct Varyings {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

#if CGPUI_EFFECT_VERTEX
StructuredBuffer<float4> effect_vertices : register(t0);
ConstantBuffer<float2> effect_viewport : register(b1);

[shader("vertex")]
Varyings vertex_main(uint vertex_id : SV_VertexID) {
    float4 v = effect_vertices[vertex_id];
    float2 clip = 2.0 * v.xy / max(effect_viewport, float2(1.0)) - 1.0;
    Varyings output;
    output.position = float4(clip.x, -clip.y, 0, 1);
    output.uv = v.zw;
    return output;
}
#else
struct EffectUniforms {
    float4 info;
    float4 coverage;
    EffectParams params;
};
ConstantBuffer<EffectUniforms> effect_uniforms : register(b0);

#include "user_effect.slang"

[shader("fragment")]
float4 fragment_main(Varyings input) : SV_Target0 {
    float4 info = effect_uniforms.info;
    EffectInput i = {input.uv, info.xy, info.z, info.w};
    float4 color = effect(i, effect_uniforms.params);
    return float4(color.rgb, saturate(color.a) * effect_uniforms.coverage.x);
}
#endif
