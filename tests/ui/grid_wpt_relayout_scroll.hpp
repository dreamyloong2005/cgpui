#pragma once

#include "cgpui/ui/element_grid.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

namespace grid_wpt {

inline cgpui::Size relayout_scroll(cgpui::GridElement& root, const std::string& change) {
  auto* item = dynamic_cast<cgpui::StyledElement*>(root.child());
  if (!item || root.children().size() != 1)
    throw std::runtime_error("expected one transformed grid item");
  cgpui::StyleOverlay overlay;
  if (change != "none") {
    const float dx = std::stof(change);
    if (!std::isfinite(dx)) throw std::runtime_error("invalid translation");
    overlay.transform = cgpui::AffineTransform::translation(dx, 0);
  }
  item->set_inline_style(overlay);
  return root.layout_grid({}).scroll_size;
}

} // namespace grid_wpt
