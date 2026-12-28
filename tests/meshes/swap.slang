MeshVaryings mesh_vertex(MeshVertex input, MeshParams params) {
    MeshVaryings output;
    float2 mirrored = float2(-input.position.x, input.position.y);
    output.position = float4(mirrored + params.v[0].xy, input.position.z, 1);
    output.color = input.color;
    return output;
}

float4 mesh_fragment(float4 color, MeshParams params) {
    return color.bgra * params.v[1];
}
