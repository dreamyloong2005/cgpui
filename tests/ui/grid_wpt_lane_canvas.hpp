#pragma once

#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/grid_lane_image.hpp"
#include "grid_wpt_frame.hpp"
#include "grid_wpt_style.hpp"

namespace grid_wpt {

// The script reads offsetTop before changing the containing block's
// height. Keep the same Grid and ImageElement through both native passes.
inline std::string lane_canvas(const Request& r, const std::string& css) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 2 || !r.boxes[1].get("image_canvas"))
    throw std::runtime_error("expected one canvas");
  const auto& b = r.boxes.front();
  const auto& n = r.boxes.back();
  const float before = b.get("initial_height"), after = b.get("final_height");
  if (!(before > 0 && after > 0 && before != after && b.get("available_width") > 0) ||
      b.values.contains("width") || b.values.contains("height"))
    throw std::runtime_error("expected a change in the external height");
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(b)});
  Images images;
  auto& item = root.children().emplace_back(images.make(n, style_for(n), true));
  auto context = r.context;
  context.profile = GridCssProfile::non_lanes;
  configure(*item, n, checked(parse_grid_placement(n.css, context)));
  const auto& grid = root.grid_template();
  const auto frame = [&](float height) {
    if (r.context.profile == GridCssProfile::lanes) {
      const bool columns = !b.get("lane_rows");
      GridLaneOptions options{.columns=columns, .intrinsic=columns};
      if (columns) options.stacking_extent = height;
      else options.available = height;
      const GridLaneImage canvas[]{ {item->grid_placement(), dynamic_cast<ImageElement&>(*item).asset()} };
      const auto result = checked(layout_grid_lane_images(grid, canvas, options));
      const auto& lanes = result.lanes;
      if (columns != lanes.columns) throw std::runtime_error("canvas lane direction changed");
      (void)checked(place_grid_lane_item(grid, lanes, 0, *item, result.sizes.at(0)));
      root.place_layout({{}, columns ? Size{lanes.grid_size, lanes.stacking_extent}
                                     : Size{lanes.stacking_extent, lanes.grid_size}});
    } else {
      LayoutInput input;
      input.constraints.max_size = {b.get("available_width"), height};
      input.constraints.min_size.height = height;
      (void)root.layout_grid(input);
    }
    if (!item->layout_bounds()) throw std::runtime_error("canvas was not laid out");
    return framed_paint(r, root, images);
  };
  const auto first = frame(before);
  return first + " | " + frame(after);
}

} // namespace grid_wpt
