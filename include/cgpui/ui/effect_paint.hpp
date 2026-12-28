#pragma once

#include "cgpui/renderer/effect_program.hpp"

namespace cgpui {

// Bounds and fallback color reside in the command's solid_rect.
struct EffectPaint {
  EffectHandle program;
  ShaderParams params;
  float time = 0;
};

} // namespace cgpui
