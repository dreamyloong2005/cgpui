// S5: one RGBA8 producer with the same extent as this mesh target.
struct MeshParams { float4 v[4]; };
[[vk::push_constant]] ConstantBuffer<MeshParams> push_constants;
[[vk::binding(0,0)]] Texture2D<float4> graph_source : register(t0, space0);

struct MeshVertex {
    [[vk::location(0)]] float3 position : POSITION0;
    [[vk::location(1)]] float4 color : COLOR0;
};
struct MeshVaryings {
    float4 position : SV_Position;
    [[vk::location(0)]] float4 color : COLOR0;
};

#include "user_graph_mesh.slang"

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
    float4 source = graph_source.Load(int3(uint2(input.position.xy), 0));
    float4 color = mesh_fragment(input.color, source, push_constants);
    return float4(color.rgb, saturate(color.a));
}
