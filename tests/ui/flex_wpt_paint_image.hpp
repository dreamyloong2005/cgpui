#pragma once

#include "cgpui/ui/element_image_nodes.hpp"
#include "cgpui/ui/paint.hpp"

#include <ostream>
#include <stdexcept>

namespace flex_wpt {

// Observe the live source and uncomposited draw. The caller records its actual
// framebuffer clip; source pixels are decoded by the independent adapter.
inline bool write_bitmap(std::ostream& out, const cgpui::PaintCommand& cmd,
                         const std::vector<cgpui::Element*>& nodes) {
  using namespace cgpui;
  if (cmd.kind == PaintCommandKind::solid_rect) return false;
  const ImageElement* source = nullptr;
  for (const auto* node : nodes) {
    if (const auto* image = dynamic_cast<const ImageElement*>(node)) {
      if (source) throw std::runtime_error("ambiguous image source");
      source = image;
    }
  }
  const auto& draw = cmd.image;
  const bool hidden = cmd.metadata == PaintMetadata{.opacity=0};
  if (!hidden && cmd.metadata != PaintMetadata{})
    throw std::runtime_error("unsupported image composition");
  if (!source || cmd.kind != PaintCommandKind::image || draw.tint || draw.source_rect ||
      !draw.asset.id.value || draw.asset.id != source->asset().id ||
      draw.asset.logical_size.width != source->asset().logical_size.width ||
      draw.asset.logical_size.height != source->asset().logical_size.height)
    throw std::runtime_error("invalid native image draw");
  const auto bounds = draw.bounds;
  out << ' ' << bounds.origin.x << ' ' << bounds.origin.y << ' ' << bounds.size.width << ' '
      << bounds.size.height << (hidden ? " Z " : " I ") << draw.asset.id.value << ' ' << draw.asset.logical_size.width
      << ' ' << draw.asset.logical_size.height;
  return true;
}

} // namespace flex_wpt
