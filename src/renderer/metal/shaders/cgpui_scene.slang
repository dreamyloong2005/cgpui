// Fixed G1 pass. Read packed SceneVertex triples as scalars: MSL float3
// would otherwise insert four bytes of padding after every triple.
StructuredBuffer<float> vertices : register(t0);
struct Camera {
  float4 x;
  float4 y;
  float4 z;
  float4 w;
};
ConstantBuffer<Camera> camera : register(b1);
Texture2D<float4> base_color : register(t0);
SamplerState base_sampler : register(s0);

struct SceneOutput {
  float4 position : SV_Position;
  float3 color : COLOR0;
  float2 uv : TEXCOORD0;
};

float3 triple(uint base) {
  return float3(vertices[base], vertices[base + 1], vertices[base + 2]);
}

[shader("vertex")]
SceneOutput cgpui_scene_vertex(uint vertex_id : SV_VertexID) {
  uint base = vertex_id * 12;
  float4 point = float4(triple(base), 1);
  float3 normal = triple(base + 3);
  float diffuse = max(0.0, dot(normal, normalize(float3(0.35, 0.65, 1.0))));
  SceneOutput output;
  output.position = float4(dot(camera.x, point), dot(camera.y, point),
                           dot(camera.z, point), dot(camera.w, point));
  output.color = triple(base + 6) * (0.35 + 0.65 * diffuse);
  output.uv = float2(vertices[base + 9], vertices[base + 10]);
  return output;
}

[shader("fragment")]
float4 cgpui_scene_fragment(SceneOutput input) : SV_Target0 {
  return float4(input.color * base_color.Sample(base_sampler, input.uv).rgb, 1);
}
