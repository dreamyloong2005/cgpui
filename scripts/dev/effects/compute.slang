// S4: bounded scatter-add, followed by a read-only fullscreen resolve.
struct ComputeParams {
    uint input_count;
    uint output_count;
    uint width;
    uint height;
    uint4 user;
};
[[vk::push_constant]] ConstantBuffer<ComputeParams> push_constants;
[[vk::binding(0,0)]] StructuredBuffer<uint> input_values : register(t0);
[[vk::binding(1,0)]] RWStructuredBuffer<uint> sums : register(u0);
[[vk::binding(2,0)]] StructuredBuffer<uint> results : register(t1);

#include "user_compute.slang"

[shader("compute")]
[numthreads(CGPUI_GROUP_SIZE, 1, 1)]
void compute_main(uint3 thread : SV_DispatchThreadID) {
    if (thread.x >= push_constants.input_count) return;
    uint2 update = compute_item(input_values[thread.x], thread.x, push_constants);
    if (update.x < push_constants.output_count)
        InterlockedAdd(sums[update.x], update.y);
}

[shader("vertex")]
#if CGPUI_DX12
float4 vertex_main(uint id : SV_VertexID) : SV_Position {
#else
float4 vertex_main(uint id : SV_VulkanVertexID) : SV_Position {
#endif
    float2 corner = float2(float((id << 1) & 2), float(id & 2));
    return float4(corner * 2.0 - 1.0, 0.0, 1.0);
}

[shader("fragment")]
float4 fragment_main(float4 position : SV_Position) : SV_Target0 {
    uint2 pixel = uint2(position.xy);
    uint bin = pixel.x * push_constants.output_count / push_constants.width;
    return display_bin(bin, results[bin], pixel, push_constants);
}
