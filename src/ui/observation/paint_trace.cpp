#include "paint_trace_internal.hpp"

#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/paint.hpp"

namespace cgpui {
namespace {
Rect local_bounds(const PaintCommand& command) {
  switch (command.kind) {
    case PaintCommandKind::solid_rect:
    case PaintCommandKind::effect: return command.solid_rect.rect;
    case PaintCommandKind::rounded_rect: return command.rounded_rect.rect;
    case PaintCommandKind::box_shadow: return command.box_shadow.bounds;
    case PaintCommandKind::backdrop_blur: return command.backdrop_blur.bounds;
    case PaintCommandKind::text: return command.text.bounds;
    case PaintCommandKind::text_selection: return command.text_selection.rect;
    case PaintCommandKind::text_caret: return command.text_caret.rect;
    case PaintCommandKind::image: return command.image.bounds;
  }
  return {};
}
} // namespace

void detail::PaintTrace::enable(PaintList& list, std::size_t limit) {
  list.paint_sample_limit_ = limit;
}

void FrameObserver::mark_paint(PaintList& list, ElementId owner, std::size_t first,
                               PaintOrigin origin) {
  if (!list.paint_sample_limit_ || !owner.value || first >= list.commands_.size()) return;
  auto& samples = list.paint_samples_;
  if (!samples.empty() && first <= samples.back().index) {
    list.paint_samples_incomplete_ = true;
    return; // Never guess which of two overlapping owners is correct.
  }
  for (auto i = first; i < list.commands_.size(); ++i) {
    if (samples.size() >= list.paint_sample_limit_) {
      list.paint_samples_incomplete_ = true;
      return;
    }
    const auto& command = list.commands_[i];
    samples.push_back({owner, i, command.kind, command.clip_rect, command.metadata, origin,
                       local_bounds(command)});
  }
}

void detail::PaintTrace::finish(PaintList& list, FrameSample& frame) {
  frame.paint_samples = std::move(list.paint_samples_);
  frame.paint_samples_incomplete = list.paint_samples_incomplete_;
}

} // namespace cgpui
