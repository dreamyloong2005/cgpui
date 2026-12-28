#include "cgpui/renderer/effect_draw.hpp"
#include "cgpui/renderer/renderer_frame.hpp"

namespace cgpui {

void RenderFrame::draw_effect(const EffectDraw& effect) {
  draw_rect(effect.fallback);
}

RendererEffectSupport Renderer::effect_support() const {
  return {false, "Custom rectangle effects are not supported by this renderer"};
}

Result<void> Renderer::prepare_effect(const EffectHandle&) {
  return std::unexpected(Error{ErrorCode::unsupported_platform, "No effect pipeline preparation"});
}

} // namespace cgpui
