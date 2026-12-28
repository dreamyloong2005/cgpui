#pragma once

#include "cgpui/ui/flex_fragment_paint.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <stdexcept>

namespace flex_wpt::manual_detail {

// The review compositor stores all document bands consecutively. Put each
// actual page draw back in its band *after* applying its transform and clip.
// Never synthesize a border on the cut edge of a continued rectangle.
inline void fragment_ink(cgpui::PaintList& output, const cgpui::PaintCommand& cmd, float band_y) {
  using namespace cgpui;
  const auto t = cmd.metadata.transform;
  if (!cmd.clip_rect || cmd.metadata.opacity != 1 ||
      t != AffineTransform::translation(t.translate_x, t.translate_y))
    throw std::runtime_error("invalid manual fragment transform or clip");
  const auto clip = *cmd.clip_rect;
  const auto emit = [&](Rect r, Color c) {
    const float x = r.origin.x + t.translate_x, y = r.origin.y + t.translate_y;
    const float l = std::max(clip.origin.x, x), top = std::max(clip.origin.y, y);
    const float right = std::min(clip.origin.x + clip.size.width, x + r.size.width);
    const float bottom = std::min(clip.origin.y + clip.size.height, y + r.size.height);
    if (right > l && bottom > top)
      output.fill_rect({{l, top+band_y}, {right-l, bottom-top}}, c);
  };
  if (cmd.kind == PaintCommandKind::solid_rect) return emit(cmd.solid_rect.rect, cmd.solid_rect.color);
  const auto& box = cmd.rounded_rect;
  const auto& radius = box.radius;
  const auto [origin, size] = box.rect;
  const auto [w, h] = size;
  const auto [x, y] = origin;
  const float b = box.border_width;
  if (cmd.kind != PaintCommandKind::rounded_rect || !box.border_color || radius.top_left ||
      radius.top_right || radius.bottom_left || radius.bottom_right || !(b > 0 && 2*b <= std::min(w, h)))
    throw std::runtime_error("unsupported page decoration");
  if (box.fill_enabled) emit(box.rect, box.color);
  emit({origin, {w, b}}, *box.border_color);
  emit({{x, y+h-b}, {w, b}}, *box.border_color);
  emit({{x, y+b}, {b, h-2*b}}, *box.border_color);
  emit({{x+w-b, y+b}, {b, h-2*b}}, *box.border_color);
}

inline void paint_bands(cgpui::PaintList& output, const cgpui::FlexElement& root,
                        std::span<const cgpui::FlexFragment> parts, cgpui::Rect sheet, float first) {
  if (parts.empty() || parts.size() > 16) throw std::runtime_error("invalid manual page count");
  for (std::size_t i = 0; i < parts.size(); ++i) {
    cgpui::PaintList list;
    const auto result = cgpui::paint_flex_fragment(root, list, sheet, first, i);
    if (!result) throw std::runtime_error(result.error().message);
    const float top = i ? 0 : sheet.size.height-first;
    for (const auto& cmd : list.commands())
      fragment_ink(output, cmd, parts[i].clip.origin.y-top);
  }
}

} // namespace flex_wpt::manual_detail
