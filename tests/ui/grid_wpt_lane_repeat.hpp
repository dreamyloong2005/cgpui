#pragma once

#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/grid_lane_ratio.hpp"
#include "grid_wpt_frame.hpp"
#include "grid_wpt_style.hpp"

namespace grid_wpt {

// A fixed or shrink-wrapped containing block with a single inline
// grid-lanes child. An offsetTop flush keeps the same native tree alive.
inline std::string lane_repeat(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const bool cols = !b.get("lane_rows");
  const auto axis = cols ? "width" : "height";
  const auto cross = cols ? "height" : "width";
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(b)});
  const auto& grid = root.grid_template();
  if (r.kind != "reftest" || !grid.lanes || r.boxes.size() > 2)
    throw std::runtime_error("unexpected repeat host");
  std::vector<GridLaneItem> items;
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    const auto& child = r.boxes[i];
    if (child.get("width") <= 0 || child.get("height") <= 0 || child.values.contains("fill_r"))
      throw std::runtime_error("expected an unpainted, fixed lane item");
    root.children().push_back(std::make_unique<StyledElement>(style_for(child)));
    const float v = child.get(axis);
    items.push_back({{}, v, v, v, child.get(cross)});
  }
  const auto ratio = r.to.empty() ? std::optional<GridAspectRatio>{}
                                  : checked(parse_grid_placement(r.to)).aspect_ratio;
  if (!r.to.empty() && !ratio) throw std::runtime_error("missing preferred lane ratio");
  const auto frame = [&](float basis) {
    const auto minimum = [&](std::string key) {
      return b.get("min_" + key) + b.get("min_" + key + "_percent") * basis / 100;
    };
    GridLaneOptions opts{.columns=cols, .available=b.get(axis), .intrinsic=!b.values.contains(axis)};
    opts.minimum = minimum(axis);
    if (b.values.contains(cross)) opts.stacking_extent = b.get(cross);
    const auto result = checked(ratio ? layout_grid_lane_ratio(grid, items, opts, *ratio, minimum(cross))
                                      : layout_grid_lanes(grid, items, opts));
    if (result.columns != cols) throw std::runtime_error("unexpected repeat orientation");
    const Size size = cols ? Size{result.grid_size, result.stacking_extent}
                           : Size{result.stacking_extent, result.grid_size};
    root.place_layout({{}, size});
    if (!items.empty())
      (void)checked(place_grid_lane_item(grid, result, 0, *root.children()[0],
                                        {r.boxes[1].get("width"), r.boxes[1].get("height")}));
    if (!b.values.contains("parent_r")) return paint(root);
    PaintList list;
    list.fill_rect({{}, {b.get("parent_width", size.width), b.get("parent_height")}}, box_color(b, "parent_"));
    root.paint(list);
    return paint_commands(list, {});
  };
  std::string initial;
  if (b.values.contains("initial_basis")) initial = frame(b.get("initial_basis")) + " | ";
  return initial + frame(b.get("basis"));
}

} // namespace grid_wpt
