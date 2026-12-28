#include "ui_internal.hpp"

namespace cgpui {

void PaintList::draw_effect(Rect bounds, EffectHandle program, const ShaderParams& params,
                            Color fallback, float time) {
  if (!program) return fill_rect(bounds, fallback);
  commands_.push_back(PaintCommand{
      .kind = PaintCommandKind::effect,
      .solid_rect = SolidRect{.rect = bounds, .color = fallback},
      .effect = std::make_shared<const EffectPaint>(std::move(program), params, time),
      .clip_rect = current_clip_rect_for(clip_stack_),
      .clip_stack = clip_stack_record_for(clip_stack_),
      .composition_stack = composition_stack_record_for(metadata_stack_),
      .metadata = metadata_stack_.empty() ? PaintMetadata{} : metadata_stack_.back()});
}

} // namespace cgpui
