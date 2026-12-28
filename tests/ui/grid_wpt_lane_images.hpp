#pragma once

#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/grid_lane_image.hpp"
#include "grid_wpt_frame.hpp"
#include "grid_wpt_style.hpp"

namespace grid_wpt {

inline std::string lane_images(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const bool rows = b.get("lane_rows") != 0;
  const auto axis = rows ? "height" : "width";
  if (r.kind != "reftest" || !(b.get(axis) > 0) || r.boxes.size() < 2 || r.boxes.size() > 129)
    throw std::runtime_error("expected a definite lane with images");
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(b)});
  std::vector<GridLaneImage> items;
  Images images;
  auto context = r.context;
  context.profile = GridCssProfile::non_lanes;
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    const auto& n = r.boxes[i];
    auto child = images.make(n, style_for(n), true);
    configure(*child, n, checked(parse_grid_placement(n.css, context)));
    items.push_back({child->grid_placement(), dynamic_cast<ImageElement&>(*child).asset()});
    root.children().push_back(std::move(child));
  }
  const auto& grid = root.grid_template();
  const auto result = checked(layout_grid_lane_images(grid, items, {.columns=!rows, .available=b.get(axis)}));
  const auto& lanes = result.lanes;
  if (lanes.columns == rows) throw std::runtime_error("unexpected lane axis");
  for (std::size_t j = 0; j < items.size(); ++j)
    (void)checked(place_grid_lane_item(grid, lanes, j, *root.children()[j], result.sizes[j]));
  const Size size = rows ? Size{b.get("width", lanes.stacking_extent), lanes.grid_size}
                         : Size{lanes.grid_size, lanes.stacking_extent};
  root.place_layout({{}, size});
  return framed_paint(r, root, images);
}

} // namespace grid_wpt
