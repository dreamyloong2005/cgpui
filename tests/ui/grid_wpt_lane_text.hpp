#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_lane_subgrid.hpp"

#include <cmath>

namespace grid_wpt {

// Grid Lanes §4.4.1 uses the container's content width for each card,
// not the width remaining after positioning earlier siblings. Measure
// the actual stacking sizes while sharing the parent's intrinsic rows.
inline void layout_lane_text(const cgpui::GridElement& root, const Box& b) {
  using namespace cgpui;
  const float width = b.get("width");
  const auto& grid = root.grid_template();
  if (!b.get("lane_rows") || !grid.lanes || grid.row_repeats.empty() ||
      b.values.contains("height") || !(width > 0))
    throw std::runtime_error("expected an intrinsic row-lanes text host");
  GridLaneOptions options{.columns=false, .intrinsic=true, .stacking_extent=width};
  std::vector<GridLaneItem> items;
  std::vector<GridLaneSubgrid> children;
  for (const auto& node : root.children()) {
    const auto* child = dynamic_cast<const GridElement*>(node.get());
    if (!child || !child->grid_template().subgrid_rows)
      throw std::runtime_error("expected a row subgrid for the lane text card");
    LayoutInput input;
    input.constraints.max_size.width = width;
    children.push_back({items.size(), *child, input});
    items.push_back({child->grid_placement()});
  }
  for (std::size_t pass = 0; pass <= items.size(); ++pass) {
    const auto result = checked(layout_grid_lane_subgrids(grid, items, options, children));
    bool changed = false;
    for (std::size_t i = 0; i < items.size(); ++i) {
      const auto& card = result.children.at(i);
      const float size = card.box.size.width;
      if (!(size > 0) || !std::isfinite(size) || !card.rows.subgrid ||
          card.subgrids.size() != 1 || !card.subgrids.front().rows.subgrid)
        throw std::runtime_error("missing nested row subgrid or invalid stacking size");
      changed |= size != items[i].stacking_size;
      items[i].stacking_size = size;
    }
    if (!changed) return;
  }
  throw std::runtime_error("unstable subgrid stacking sizes");
}

} // namespace grid_wpt
