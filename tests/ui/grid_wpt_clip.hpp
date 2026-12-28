#pragma once

#include "grid_wpt_images.hpp"
#include "grid_wpt_image_clip.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace grid_wpt {

inline void check_clip(const cgpui::PaintCommand& cmd, const Images& images) {
  const auto& stack = cmd.clip_stack;
  if (!cmd.clip_rect && !stack.full_depth) return;
  const auto same = [&](cgpui::Rect clip) {
    const auto& r = *cmd.clip_rect;
    return r.origin.x == clip.origin.x && r.origin.y == clip.origin.y &&
           r.size.width == clip.size.width && r.size.height == clip.size.height;
  };
  if (stack.truncated ||
      stack.clips.size() != stack.full_depth || !stack.full_depth || !cmd.clip_rect ||
      !stack.current_clip_rect || !same(*stack.current_clip_rect) || !same(stack.clips.back()))
    throw std::runtime_error("unsupported or incomplete native paint clip");
  if (cmd.kind == cgpui::PaintCommandKind::solid_rect || cmd.kind == cgpui::PaintCommandKind::rounded_rect) return;
  if (cmd.kind == cgpui::PaintCommandKind::text) return;
  if (cmd.kind == cgpui::PaintCommandKind::image) {
    const auto color = images.color(cmd.image);
    if (color && (!color->a || contained_image(cmd.image.bounds, *cmd.clip_rect))) return;
  }
  throw std::runtime_error("unsupported clipped command");
}

inline cgpui::Rect clipped_fill(const cgpui::PaintCommand& cmd, cgpui::Rect r) {
  // PaintList intersects nested clips as they are pushed. The resulting
  // framebuffer rectangle is authoritative for untransformed solid fills.
  if (!cmd.clip_rect) return r;
  const auto c = *cmd.clip_rect;
  for (auto [p, s] : {r, c}) {
    if (!(s.width >= 0 && s.height >= 0 && std::isfinite(p.x + s.width) && std::isfinite(p.y + s.height)))
      throw std::runtime_error("invalid clipped rectangle");
  }
  const float x = std::max(r.origin.x, c.origin.x), y = std::max(r.origin.y, c.origin.y);
  const float end = std::min(r.origin.x + r.size.width, c.origin.x + c.size.width);
  const float bottom = std::min(r.origin.y + r.size.height, c.origin.y + c.size.height);
  return {{x, y}, {std::max(0.F, end - x), std::max(0.F, bottom - y)}};
}
inline cgpui::Rect clipped_fill(const cgpui::PaintCommand& cmd) { return clipped_fill(cmd, cmd.solid_rect.rect); }

} // namespace grid_wpt
