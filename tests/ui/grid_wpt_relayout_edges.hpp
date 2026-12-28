#pragma once

#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_grid.hpp"

namespace grid_wpt {

// Two offsetLeft reads force layout before the final paint. Keep both
// nodes alive: stale used padding, margins or constraints must be observable.
inline cgpui::GridLayout relayout_edges(cgpui::GridElement& root, const Request& r,
                                        cgpui::LayoutInput input) {
  if (r.kind != "reftest" || r.boxes.size() != 2 || root.children().size() != 1 ||
      r.underlying.empty() || r.to.empty() || r.to == r.underlying)
    throw std::runtime_error("invalid item edge reflow");
  auto& item = *root.children().front();
  const auto& leaf = r.boxes[1];
  auto result = root.layout_grid(input);
  for (const auto* change : {&r.underlying, &r.to}) {
    configure(item, leaf, checked(cgpui::parse_grid_placement(leaf.css + ";" + *change, r.context)));
    result = root.layout_grid(input);
    if (!item.layout_bounds()) throw std::runtime_error("missing item after edge reflow");
  }
  return result;
}

} // namespace grid_wpt
