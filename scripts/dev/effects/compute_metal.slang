// S4 Metal. The host clears sums and ends the compute encoder before resolve.
struct ComputeParams {
    uint input_count;
    uint output_count;
    uint width;
    uint height;
    uint4 user;
};

#if CGPUI_COMPUTE_STAGE != 1
#include "user_compute.slang"
#endif

#if CGPUI_COMPUTE_STAGE == 0
StructuredBuffer<uint> input_values : register(t0);
RWStructuredBuffer<uint> sums : register(u1);
ConstantBuffer<ComputeParams> compute_uniforms : register(b2);

[shader("compute")]
[numthreads(CGPUI_GROUP_SIZE, 1, 1)]
void compute_main(uint3 id : SV_DispatchThreadID) {
    if (id.x >= compute_uniforms.input_count) return;
    uint2 update = compute_item(input_values[id.x], id.x, compute_uniforms);
    if (update.x < compute_uniforms.output_count)
        InterlockedAdd(sums[update.x], update.y);
}
#elif CGPUI_COMPUTE_STAGE == 1
[shader("vertex")]
float4 vertex_main(uint id : SV_VertexID) : SV_Position {
    float2 corner = float2(float((id << 1) & 2), float(id & 2));
    return float4(corner * 2.0 - 1.0, 0.0, 1.0);
}
#else
StructuredBuffer<uint> results : register(t0);
ConstantBuffer<ComputeParams> compute_uniforms : register(b1);

[shader("fragment")]
float4 fragment_main(float4 position : SV_Position) : SV_Target0 {
    uint2 pixel = uint2(position.xy);
    uint bin = pixel.x * compute_uniforms.output_count / compute_uniforms.width;
    return display_bin(bin, results[bin], pixel, compute_uniforms);
}
#endif
