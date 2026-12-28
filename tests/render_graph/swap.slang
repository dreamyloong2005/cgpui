MeshVaryings mesh_vertex(MeshVertex input, MeshParams params) {
    MeshVaryings output;
    output.position = float4(input.position, 1);
    output.color = input.color;
    return output;
}

float4 mesh_fragment(float4 color, float4 source, MeshParams params) {
    return source.bgra * color * params.v[0];
}
