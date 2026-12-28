#pragma once

#include "cgpui/renderer/effect_draw.hpp"
#include "cgpui/renderer/planning/rect_geometry_types.hpp"

namespace cgpui {

struct EffectVertex {
  std::array<float, 2> position;
  std::array<float, 2> uv;
  std::array<float, 4> info;
  float opacity;
  ShaderParams params;
};

struct EffectGeometry {
  EffectHandle program;
  std::vector<EffectVertex> vertices;
  std::vector<std::uint32_t> indices;
  std::vector<RectDrawRange> draws;
};

[[nodiscard]] Result<EffectGeometry> build_effect_geometry(const EffectDraw&, DpiScale);

} // namespace cgpui
