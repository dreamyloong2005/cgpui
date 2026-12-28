#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_frame.hpp"
#include "cgpui/ui/grid_lane_inheritance.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"

namespace grid_wpt {

// The outer context assigns the tracks. Never infer eligibility or the
// child's track widths from the selected line or the reference color.
inline std::string formatting_context(const Request& r, const std::string& css) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.property != "grid-panel" || r.boxes.size() != 3 ||
      r.boxes[1].get("child_count") != 1)
    throw std::runtime_error("expected one subgrid panel");
  const auto& b = r.boxes.front();
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(b)});
  Images images;
  std::size_t index = 1;
  root.children().push_back(build_item(r, index, images));
  auto& child = dynamic_cast<GridElement&>(*root.children()[0]);
  const bool cols = !b.get("lane_rows");
  const auto* axis = cols ? "width" : "height";
  const auto* stack = cols ? "height" : "width";
  GridLayout assigned;
  if (b.get("outer_lanes")) {
    const GridLaneItem items[]{{child.grid_placement(), r.boxes[1].get(axis), r.boxes[1].get(axis),
                                -1, r.boxes[1].get(stack)}};
    const GridLaneSubgrid shared[]{{0, child}};
    auto out = checked(layout_grid_lane_subgrids(root.grid_template(), items,
        {.columns=cols, .intrinsic=true, .stacking_extent=b.get(stack)}, shared));
    assigned = std::move(out.children.at(0));
    const Size size = cols ? Size{out.lanes.grid_size, out.lanes.stacking_extent}
                           : Size{out.lanes.stacking_extent, out.lanes.grid_size};
    root.set_layout_bounds({{}, size});
    child.place_layout(checked(grid_lane_margin_box(root.grid_template(), out.lanes,
                                                   0, child.grid_placement(), assigned.box.size)));
  } else {
    LayoutInput input;
    input.constraints.max_size.width = b.get("available_width", input.constraints.max_size.width);
    auto layout = root.layout_grid(input);
    if (!layout.subgrids.empty()) assigned = std::move(layout.subgrids.front());
  }
  if (b.get("child_lanes")) {
    auto& leaf = *child.children().at(0);
    const auto& grid = child.grid_template();
    const auto bounds = child.layout_bounds().value();
    const float cross = cols ? bounds.size.height : bounds.size.width;
    const auto& box = r.boxes[2];
    const float length = box.get(stack, cross * box.get(std::string(stack)+"_percent") / 100);
    GridLaneOptions options{.columns=cols, .available=cols ? bounds.size.width : bounds.size.height,
                            .stacking_extent=cross};
    const GridLaneItem items[]{{leaf.grid_placement(), 0, 0, 0, length}};
    auto lanes = checked(grid.shares_axis(cols)
        ? layout_subgridded_grid_lanes(grid, assigned, items, options)
        : layout_grid_lanes(grid, items, options));
    const float breadth = lanes.areas.at(0).grid_size;
    const Size size = cols ? Size{breadth, length} : Size{length, breadth};
    (void)checked(place_grid_lane_item(grid, lanes, 0, leaf, size, bounds.origin));
  }
  return framed_paint(r, root, images);
}

} // namespace grid_wpt
