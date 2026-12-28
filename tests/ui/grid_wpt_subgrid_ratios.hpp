#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/element_grid.hpp"

#include <cmath>
#include <utility>

namespace grid_wpt {

inline void update_subgrid_ratios(cgpui::GridElement& root, const Request& r, cgpui::LayoutInput input) {
  using namespace cgpui;
  if (r.property != "grid-panel" || r.kind != "reftest" || r.boxes.size() != 5 ||
      !r.boxes.front().get("ordinary_grid_root") || root.children().size() != 2)
    throw std::runtime_error("invalid lane ratio reflow");
  const auto initial = root.layout_grid(input);
  if (initial.subgrids.size() != 2) throw std::runtime_error("missing lane measurements");
  for (std::size_t i = 0; i < 2; ++i) {
    auto& child = dynamic_cast<GridElement&>(*root.children()[i]);
    if (!child.grid_template().lanes || child.children().size() != 1)
      throw std::runtime_error("missing shared lane ratio item");
    auto& leaf = *child.children().front();
    auto p = leaf.grid_placement();
    const float ratio = r.boxes.at(2 + 2*i).get("updated_ratio");
    if (!leaf.layout_bounds() || !p.aspect_ratio || !(ratio > 0) || !std::isfinite(ratio))
      throw std::runtime_error("missing initial ratio or invalid update");
    p.aspect_ratio = GridAspectRatio{ratio, 1};
    leaf.set_grid_placement(std::move(p));
  }
}

} // namespace grid_wpt
