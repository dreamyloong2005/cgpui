#pragma once

#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

namespace flex_wpt {

// A one-row table shares the first baseline of the row with the flex
// container. Walk the cell's line box from the physical block-start edge.
inline std::optional<float> row_baseline(const cgpui::StyledElement& table, float gap,
                                         cgpui::Size size, cgpui::DpiScale scale, bool last, bool x) {
  using namespace cgpui;
  const auto& p = table.grid_placement();
  const bool reverse = x && p.writing_mode == GridWritingMode::vertical_rl;
  const auto edge = [=](const EdgeSizes& e) { return !x ? e.top : reverse ? e.right : e.left; };
  float offset = gap + edge(table.style().margin);
  auto* current = &table;
  while (current->children().size() == 1) {
    const auto& s = current->style();
    offset += edge(s.padding) + edge(s.border_width);
    const auto& child = current->children().front();
    current = dynamic_cast<const StyledElement*>(child.get());
    if (!current) return {};
    if (!current->children().empty()) continue;
    if (const auto* run = dynamic_cast<const GridIntrinsicMeasurement*>(current)) {
      LayoutInput input;
      input.scale = scale;
      const auto placed = current->layout_bounds();
      const auto natural = current->layout(input).size;
      if (placed) current->place_layout(*placed);
      const auto base = run->grid_baseline(natural, scale, last, x);
      if (base) return reverse ? size.width - offset - natural.width + *base : offset + *base;
    }
    break;
  }
  return {};
}

} // namespace flex_wpt
