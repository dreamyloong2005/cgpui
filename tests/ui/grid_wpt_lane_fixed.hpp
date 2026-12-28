#pragma once

#include "cgpui/ui/grid_lane_item.hpp"
#include "grid_wpt_style.hpp"
#include "grid_wpt_bounds.hpp"

namespace grid_wpt {

inline std::string lane_fixed(const Request& r, cgpui::GridElement& root,
                              cgpui::GridLaneOptions options, float frame_x, float frame_y) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const auto& edge = root.style().border_width;
  const auto mode = root.grid_template().writing_mode;
  if (r.kind != "geometry" || !options.columns || mode != GridWritingMode::horizontal_tb)
    throw std::runtime_error("expected horizontal fixed-content lane geometry");
  std::vector<GridLaneBox> boxes;
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    const auto& n = r.boxes[i];
    const auto p = checked(parse_grid_placement(n.css, r.context));
    const Size intrinsic{n.get("block_width", -1), n.get("block_height", -1)};
    boxes.push_back({p, intrinsic, intrinsic});
    auto child = std::make_unique<StyledElement>(style_for(n));
    configure(*child, n, p);
    root.children().push_back(std::move(child));
  }
  const auto measured = checked(layout_grid_lane_boxes(root.grid_template(), boxes, options));
  root.set_layout_bounds({{}, {measured.lanes.grid_size + frame_x, b.get("height") + frame_y}});
  for (std::size_t i = 0; i < boxes.size(); ++i) {
    const auto& a = measured.lanes.areas[i];
    const auto size = measured.sizes[i];
    const auto& child = root.children()[i];
    (void)child->layout({.constraints = {size, size}});
    child->place_layout({{a.grid_offset + edge.left, a.stacking_offset + edge.top}, size});
  }
  return measured_bounds(root);
}

} // namespace grid_wpt
