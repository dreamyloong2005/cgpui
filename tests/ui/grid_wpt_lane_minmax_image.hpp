#pragma once

#include "grid_wpt_frame.hpp"
#include "grid_wpt_style.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/grid_lane_item.hpp"

namespace grid_wpt {

// Supply the measured natural outer size and the real, fixed decorations.
// No alignment, automatic minimum or ratio transfer is resolved by the host.
inline std::string lane_minmax_image(const Request& r, cgpui::GridElement& root, const Images& images,
                                     cgpui::GridLaneOptions options) {
  using namespace cgpui;
  const auto& grid = root.grid_template();
  const auto& nodes = root.children();
  if (r.kind != "reftest" || nodes.empty() || nodes.size() > 2 || nodes.size()+1 != r.boxes.size() ||
      !dynamic_cast<const ImageElement*>(nodes.front().get()))
    throw std::runtime_error("expected a single intrinsic lane image");
  const auto& image = *nodes.front();
  const auto& style = measured_style(image);
  const auto dx = style.padding.left + style.padding.right;
  const auto dy = style.padding.top + style.padding.bottom;
  const auto natural = image.layout({}).size;
  const auto column = options.columns;
  std::vector<GridLaneBox> boxes{{image.grid_placement(), natural, natural, Size{dx, dy}}};
  if (nodes.size() == 2) {
    const auto& next = nodes.back()->grid_placement();
    if (!next.aspect_ratio) throw std::runtime_error("expected an empty ratio item");
    boxes.push_back({next, {}, {}});
  }
  const auto result = checked(layout_grid_lane_boxes(grid, boxes, options));
  const auto& lanes = result.lanes;
  const auto& edge = root.style().border_width;
  Size size = column ? Size{lanes.grid_size, lanes.stacking_extent} : Size{lanes.stacking_extent, lanes.grid_size};
  size.width += edge.left + edge.right;
  size.height += edge.top + edge.bottom;
  root.place_layout({{}, size});
  for (std::size_t i = 0; i < nodes.size(); ++i)
    (void)checked(place_grid_lane_item(grid, lanes, i, *nodes[i], result.sizes[i], {edge.left, edge.top}));
  return framed_paint(r, root, images);
}

} // namespace grid_wpt
