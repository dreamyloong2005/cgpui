#pragma once

#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_grid.hpp"

namespace grid_wpt {

// Apply the declaration to the same object whose intrinsic contribution
// was already used by the previous layout, including orthogonal subgrids.
inline void resize_terminal_item(cgpui::GridElement& root, const Request& r,
                                 const cgpui::LayoutInput* flush = nullptr) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() < 3 || !r.to.starts_with("width:"))
    throw std::runtime_error("invalid nested resize");
  if (flush) (void)root.layout_grid(*flush);
  Element* current = &root;
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    auto* grid = dynamic_cast<GridElement*>(current);
    if (!grid || grid->children().size() != 1)
      throw std::runtime_error("ambiguous nested resize");
    current = grid->children().front().get();
  }
  if (!current->layout_bounds() || dynamic_cast<GridElement*>(current))
    throw std::runtime_error("missing initial subgrid measurement");
  const auto& box = r.boxes.back();
  auto context = r.context;
  context.profile = GridCssProfile::non_lanes;
  configure(*current, box, checked(parse_grid_placement(box.css + ";" + r.to, context)));
}

inline void resize_repeat(cgpui::GridElement& root, const Request& r, cgpui::LayoutInput& input) {
  if (r.kind != "reftest" || !root.children().empty() || (r.to != "width" && r.to != "height"))
    throw std::runtime_error("invalid repeat resize host");
  auto& bound = r.to == "width" ? input.constraints.min_size.width : input.constraints.min_size.height;
  const auto& b = r.boxes.front();
  bound = b.get("initial_minimum", -1);
  if (bound < 0 || b.get("final_minimum", -1) < 0) throw std::runtime_error("missing repeat bounds");
  auto initial = input;
  if (r.to == "width") initial.constraints.max_size.width = b.get("initial_width");
  (void)root.layout_grid(initial);
  bound = b.get("final_minimum");
}

} // namespace grid_wpt
