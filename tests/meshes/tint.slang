MeshVaryings mesh_vertex(MeshVertex input, MeshParams params) {
    MeshVaryings output;
    output.position = float4(input.position.xy + params.v[0].xy, input.position.z, 1);
    output.color = input.color;
    return output;
}

float4 mesh_fragment(float4 color, MeshParams params) {
    return color * params.v[1];
}
