#pragma once

#include "cgpui/renderer/effect_program.hpp"
#include "cgpui/renderer/renderer_frame.hpp"
#include <span>

namespace cgpui_test {
struct DamageLayer {
  const char* label;
  unsigned backdrops = 0;
};

// Ten geometry frames before and after each layer. The caller supplies
// independent content checks, including when the layer is absent (index 0).
struct DamageLayers {
  const char* report;
  std::span<const DamageLayer> layers;
  void (*paint)(cgpui::RenderFrame&, unsigned layer, unsigned step, const cgpui::EffectHandle&);
  bool (*visible)(const cgpui::RendererFramePixels&, const cgpui::RendererFrameDiagnosticSnapshot&,
                  unsigned layer, unsigned step);
};

int verify_damage_layers(const DamageLayers& scene, const cgpui::EffectHandle& effect = {});
int verify_damage_backdrops(const cgpui::EffectHandle& effect = {});
} // namespace cgpui_test
