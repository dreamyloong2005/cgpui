// S3 transport: positions are clip-space Y-up, depth in [0, w].
struct MeshParams { float4 v[4]; };
[[vk::push_constant]] ConstantBuffer<MeshParams> push_constants;

struct MeshVertex {
    [[vk::location(0)]] float3 position : POSITION0;
    [[vk::location(1)]] float4 color : COLOR0;
};
struct MeshVaryings {
    float4 position : SV_Position;
    [[vk::location(0)]] float4 color : COLOR0;
};

#include "user_mesh.slang"

[shader("vertex")]
MeshVaryings vertex_main(MeshVertex input) {
    MeshVaryings output = mesh_vertex(input, push_constants);
#if !CGPUI_CLIP_Y_UP
    output.position.y = -output.position.y;
#endif
    return output;
}

[shader("fragment")]
float4 fragment_main(MeshVaryings input) : SV_Target0 {
    // Straight alpha is used by source-over; the opaque target stores RGB only.
    float4 color = mesh_fragment(input.color, push_constants);
    return float4(color.rgb, saturate(color.a));
}
