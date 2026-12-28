// S2. Both attachments are RGBA8 UNORM; only the second is sampled by UI.
// Match detail::FilterConstants. Integer fetches need no sampler or UV rounding.
struct FilterConstants {
  float2 texel_size;
  float side;
  uint vertical;
};
ConstantBuffer<FilterConstants> weights : register(b0);
Texture2D<float4> source_image : register(t0);

[shader("vertex")]
float4 cgpui_filter_vertex(uint id : SV_VertexID) : SV_Position {
  float2 corner = float2(float((id << 1) & 2), float(id & 2));
  return float4(corner * 2.0 - 1.0, 0.0, 1.0);
}

float4 tap(int2 p, int2 last) {
  float4 color = source_image.Load(int3(clamp(p, int2(0), last), 0));
  if (weights.vertical == 0) color.rgb *= color.a;
  return color;
}

[shader("fragment")]
float4 cgpui_filter_fragment(float4 position : SV_Position) : SV_Target0 {
  uint width, height;
  source_image.GetDimensions(width, height);
  int2 last = int2(width, height) - 1;
  int2 p = int2(position.xy);
  int2 delta = weights.vertical == 0 ? int2(1, 0) : int2(0, 1);
  float4 result = (tap(p - delta, last) + tap(p + delta, last)) * weights.side
                + tap(p, last) * (1.0 - 2.0 * weights.side);
  if (weights.vertical != 0)
    result.rgb = result.a > 0 ? result.rgb / result.a : float3(0);
  return result;
}
