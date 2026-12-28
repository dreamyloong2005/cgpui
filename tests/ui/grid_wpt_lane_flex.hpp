#pragma once

#include "cgpui/ui/grid_flex_item.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/grid_lane_item.hpp"
#include "grid_wpt_bounds.hpp"
#include "grid_wpt_style.hpp"

namespace grid_wpt {

// Unconstrained column flex host, no growth or shrinkage. One fixed
// child in a single auto track has the same min/max-content block size.
// Let the native lanes engine measure it, then lay it out again at the
// hypothetical flex size even if the fixed child overflows that size.
inline std::string lane_flex_bounds(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  if (r.kind != "geometry" || r.context.profile != GridCssProfile::lanes || r.boxes.size() != 2 ||
      !b.values.contains("width") || !b.values.contains("scrollable_x") ||
      !b.values.contains("scrollable_y"))
    throw std::runtime_error("expected a fixed-width flex item");
  const auto& leaf = r.boxes[1];
  GridElement root(checked(parse_grid_template(css, r.context)), {.base = style_for(b)});
  configure(root, b, checked(parse_grid_placement(b.css, r.context)));
  const auto& grid = root.grid_template();
  const Size fixed{leaf.get("width", -1), leaf.get("height", -1)};
  const GridLaneBox boxes[]{{checked(parse_grid_placement(leaf.css, r.context)), fixed, fixed}};
  const bool cols = !b.get("lane_rows");
  const float width = b.get("width");
  GridLaneOptions options{.columns = cols, .available = cols ? width : 0, .intrinsic = !cols};
  if (!cols) options.stacking_extent = width;
  const auto first = checked(layout_grid_lane_boxes(grid, boxes, options));
  if (first.lanes.columns != cols || first.lanes.tracks.sizes.size() != 1)
    throw std::runtime_error("expected a single flex item track");
  auto item = root.grid_placement();
  item.limits.width = GridItemLimit{width};
  const float content = cols ? first.lanes.stacking_size : first.lanes.grid_size;
  const auto height = checked(grid_flex_hypothetical_size(item, GridFlexAxis::height,
                                                          b.get("flex_basis", -1), content));
  options.intrinsic = false;
  if (cols) options.stacking_extent = height;
  else options.available = height;
  const auto final = checked(layout_grid_lane_boxes(grid, boxes, options));
  const Size size = cols ? Size{final.lanes.grid_size, final.lanes.stacking_extent}
                         : Size{final.lanes.stacking_extent, final.lanes.grid_size};
  root.set_layout_bounds({{}, size});
  auto child = std::make_unique<StyledElement>(style_for(leaf));
  configure(*child, leaf, boxes[0].placement);
  const auto bounds = checked(grid_lane_margin_box(grid, final.lanes, 0, boxes[0].placement,
                                                   final.sizes.front()));
  (void)child->layout({.constraints = {bounds.size, bounds.size}});
  child->place_layout(bounds);
  root.children().push_back(std::move(child));
  return measured_bounds(root);
}

} // namespace grid_wpt
