#include "effect_geometry_internal.hpp"

#include "../renderer_device_pixels_internal.hpp"
#include "cgpui/renderer/planning/solid_rect_geometry.hpp"

#include <cmath>
#include <utility>

namespace cgpui {
Result<EffectGeometry> build_effect_geometry(const EffectDraw& draw, DpiScale scale) {
  const auto invalid = [] {
    return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid rectangle effect input"});
  };
  if (!draw.program || !std::isfinite(draw.time) ||
      !std::isfinite(scale.value) || scale.value <= 0) return invalid();
  for (const auto& slot : draw.params.v)
    for (float v : slot) if (!std::isfinite(v)) return invalid();

  // Do not let the placeholder's alpha influence the actual effect.
  auto device = renderer_to_device_pixels(draw.fallback, scale);
  device.color.a = 1;
  auto rect = build_solid_rect_geometry(std::span{&device, 1});
  const auto size = draw.fallback.rect.size;
  EffectGeometry output{.program = draw.program};
  if (rect.vertices.empty()) return output;
  constexpr std::array<float, 2> uv[] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
  output.vertices.reserve(4);
  for (std::size_t i = 0; i < 4; ++i) {
    const auto& vertex = rect.vertices[i];
    if (!std::isfinite(vertex.position[0]) || !std::isfinite(vertex.position[1]) ||
        !std::isfinite(vertex.color[3])) return invalid();
    output.vertices.push_back({vertex.position, uv[i],
        {size.width, size.height, scale.value, draw.time}, vertex.color[3], draw.params});
  }
  output.indices = std::move(rect.indices);
  output.draws = std::move(rect.draws);
  return output;
}
} // namespace cgpui
