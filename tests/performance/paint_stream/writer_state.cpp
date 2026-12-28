#include "writer_state.hpp"
#include "../../../src/ui/paint_clip.hpp"
#include "../../../src/ui/paint_clip_transform.hpp"
#include "../../../src/ui/ui_paint_internal.hpp"

namespace lab::paint_stream {
using namespace cgpui;

WriterState::WriterState(std::size_t bytes) : remaining_(bytes) {}

bool WriterState::begin(std::size_t cost) {
  if (!valid_) return false;
  valid_ = false;
  if (cost > remaining_) return false;
  remaining_ -= cost;
  return true;
}

void WriterState::push_clip(Rect rect) {
  if (!begin(0)) return;
  const auto transform = metadata_.empty() ? AffineTransform::identity() : metadata_.back().transform;
  clips_.push_back(effective_nested_clip_rect(clips_, transform_clip_rect_to_framebuffer_aabb(rect, transform)));
  valid_ = true;
}

void WriterState::pop_clip() {
  if (!clips_.empty()) clips_.pop_back();
}

void WriterState::push_metadata(PaintMetadata metadata) {
  if (!begin(0)) return;
  if (!metadata_.empty()) metadata = compose_paint_metadata(metadata_.back(), metadata);
  metadata_.push_back(metadata);
  valid_ = true;
}

void WriterState::pop_metadata() {
  if (!metadata_.empty()) metadata_.pop_back();
}

void WriterState::capture(std::optional<Rect>& rect, RendererClipStackRecord& clips,
                          RendererCompositionStackRecord& composition, PaintMetadata& metadata) const {
  rect = current_clip_rect_for(clips_);
  clips = clip_stack_record_for(clips_);
  composition = composition_stack_record_for(metadata_);
  metadata = metadata_.empty() ? PaintMetadata{} : metadata_.back();
}

} // namespace lab::paint_stream
