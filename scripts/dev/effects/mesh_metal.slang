// S3 uses the same Y-up clip space and straight alpha as the DX12 wrapper.
struct MeshParams { float4 v[4]; };
struct MeshVertex {
    float3 position;
    float4 color;
};
struct MeshVaryings {
    float4 position : SV_Position;
    float4 color : COLOR0;
};

#include "user_mesh.slang"

#if CGPUI_MESH_VERTEX
// Read scalars to support packed float3 and arbitrary validated MeshLayout.
// Stride, position offset and color offset are in floats, not bytes.
StructuredBuffer<float> mesh_vertices : register(t0);
ConstantBuffer<MeshParams> mesh_uniforms : register(b1);
ConstantBuffer<uint4> mesh_layout : register(b2);

[shader("vertex")]
MeshVaryings vertex_main(uint vertex_id : SV_VertexID) {
    uint base = vertex_id * mesh_layout.x;
    uint p = base + mesh_layout.y;
    uint c = base + mesh_layout.z;
    MeshVertex input;
    input.position = float3(mesh_vertices[p], mesh_vertices[p + 1], mesh_vertices[p + 2]);
    input.color = float4(mesh_vertices[c], mesh_vertices[c + 1], mesh_vertices[c + 2], mesh_vertices[c + 3]);
    return mesh_vertex(input, mesh_uniforms);
}
#else
ConstantBuffer<MeshParams> mesh_uniforms : register(b0);

[shader("fragment")]
float4 fragment_main(MeshVaryings input) : SV_Target0 {
    float4 color = mesh_fragment(input.color, mesh_uniforms);
    return float4(color.rgb, saturate(color.a));
}
#endif
