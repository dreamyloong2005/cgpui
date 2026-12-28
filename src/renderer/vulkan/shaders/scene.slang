// G1 fixed opaque depth-tested triangles. Camera rows are explicit so that
// both compilers use the very same 64-byte push/root constant layout.
struct Camera {
  float4 x;
  float4 y;
  float4 z;
  float4 w;
};
[[vk::push_constant]] ConstantBuffer<Camera> camera;
[[vk::binding(0, 0)]] Sampler2D base_color;

struct SceneInput {
  [[vk::location(0)]] float3 position : POSITION;
  [[vk::location(1)]] float3 normal : NORMAL;
  [[vk::location(2)]] float3 color : COLOR;
  [[vk::location(3)]] float2 uv : TEXCOORD;
};

struct Varyings {
  float4 position : SV_Position;
  [[vk::location(0)]] float3 color : COLOR;
  [[vk::location(1)]] float2 uv : TEXCOORD;
};

[shader("vertex")]
Varyings vertex_main(SceneInput input) {
  float4 point = float4(input.position, 1);
  Varyings output;
  output.position = float4(dot(camera.x, point), dot(camera.y, point),
                           dot(camera.z, point), dot(camera.w, point));
#if !CGPUI_CLIP_Y_UP
  output.position.y = -output.position.y;
#endif
  float diffuse = max(0.0, dot(input.normal, normalize(float3(0.35, 0.65, 1.0))));
  output.color = input.color * (0.35 + 0.65 * diffuse);
  output.uv = input.uv;
  return output;
}

[shader("fragment")]
float4 fragment_main(Varyings input) : SV_Target0 {
  return float4(input.color * base_color.Sample(input.uv).rgb, 1);
}
