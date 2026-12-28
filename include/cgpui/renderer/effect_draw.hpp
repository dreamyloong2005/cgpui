#pragma once

#include "cgpui/renderer/effect_program.hpp"
#include "cgpui/renderer/renderer_commands.hpp"

namespace cgpui {

// Uses the same logical bounds, clipping, transform and opacity as a solid rect.
struct EffectDraw {
  SolidRect fallback;
  EffectHandle program;
  ShaderParams params;
  float time = 0;
};

} // namespace cgpui
