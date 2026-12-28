// S2. A single read-only texture view per pass; never sample the destination.
struct FilterConstants {
  float2 texel_size;
  float side;
  uint vertical;
};
[[vk::push_constant]] ConstantBuffer<FilterConstants> kernel;
[[vk::binding(0, 0)]] Sampler2D source_image;

[shader("vertex")]
#if CGPUI_DX12
float4 vertex_main(uint id : SV_VertexID) : SV_Position {
#else
// First vertex is always zero. Read VertexIndex without requiring BaseVertex.
float4 vertex_main(uint id : SV_VulkanVertexID) : SV_Position {
#endif
  float2 corner = float2(float((id << 1) & 2), float(id & 2));
  return float4(corner * 2.0 - 1.0, 0.0, 1.0);
}

float4 tap(float2 uv) {
  float4 color = source_image.Sample(uv);
  // Horizontal writes premultiplied RGBA8. A transparent texel's hidden
  // color must not bleed into a visible neighbor.
  if (kernel.vertical == 0) color.rgb *= color.a;
  return color;
}

[shader("fragment")]
float4 fragment_main(float4 position : SV_Position) : SV_Target0 {
  float2 uv = position.xy * kernel.texel_size;
  float2 delta = kernel.vertical == 0 ? float2(kernel.texel_size.x, 0)
                                     : float2(0, kernel.texel_size.y);
  float4 result = (tap(uv - delta) + tap(uv + delta)) * kernel.side
                + tap(uv) * (1.0 - 2.0 * kernel.side);
  // The ordinary image compositor expects straight alpha.
  if (kernel.vertical != 0)
    result.rgb = result.a > 0 ? result.rgb / result.a : float3(0);
  return result;
}
