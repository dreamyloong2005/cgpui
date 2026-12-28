#pragma once

#include "flex_wpt_print_image.hpp"

#include <cmath>

namespace flex_wpt {

// The supported documents have exactly one opaque draw per printed page.
// Preserve the full physical draw and its framebuffer clip independently;
// the pixel comparator must see both, including negative continuation offsets.
inline void print_draw(std::ostream& out, const cgpui::FlexElement& root, const cgpui::Element& node,
                       const cgpui::PaintList& list, bool image, bool first) {
  using namespace cgpui;
  if (list.commands().size() != 1) throw std::runtime_error("missing or extra printed draw");
  const auto& cmd = list.commands().front();
  const auto& transform = cmd.metadata.transform;
  if (!cmd.clip_rect || cmd.metadata.opacity != 1 ||
      transform != AffineTransform::translation(transform.translate_x, transform.translate_y))
    throw std::runtime_error("unsupported printed clip or composition");
  const auto& fill = cmd.solid_rect;
  if (!image && (cmd.kind != PaintCommandKind::solid_rect || fill.color.a != 1))
    throw std::runtime_error("unsupported printed float draw");
  const auto rect = image ? print_image(out, root, node, cmd, first) : fill.rect;
  const auto& clip = *cmd.clip_rect;
  out << rect.origin.x + transform.translate_x << ' ' << rect.origin.y + transform.translate_y << ' '
      << rect.size.width << ' ' << rect.size.height << ' ' << clip.origin.x << ' ' << clip.origin.y
      << ' ' << clip.size.width << ' ' << clip.size.height << ' ';
  if (!image) {
    const auto channel = [](float c) {
      if (!(c >= 0 && c <= 1)) throw std::runtime_error("bad printed color");
      return static_cast<int>(std::lround(c * 255));
    };
    out << ((channel(fill.color.r) << 16) | (channel(fill.color.g) << 8) | channel(fill.color.b)) << ' ';
  }
}

} // namespace flex_wpt
