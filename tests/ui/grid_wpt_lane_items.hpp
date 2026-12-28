#pragma once

#include "cgpui/ui/grid_lane_item.hpp"
#include "grid_wpt_bounds.hpp"
#include "grid_wpt_lanes_measurement.hpp"
#include "grid_wpt_style.hpp"

namespace grid_wpt {

// This adapter supplies outer measurements of Ahem, empty fixed boxes,
// and an unbreakable ::before block. The declarations and available size,
// not the expected CSSOM strings, are the inputs to the native API.
inline cgpui::GridLaneBox measure_lane_item(const Request& r, const Box& n) {
  using namespace cgpui;
  if (n.values.contains("child_count") || n.get("absolute"))
    throw std::runtime_error("expected an in-flow lane measurement");
  auto p = checked(parse_grid_placement(n.css, r.context));
  const auto dx = lane_dx(n), dy = lane_dy(n);
  const float low = n.get("min_content") + dx, high = n.get("max_content") + dx;
  if (!(low <= high)) throw std::runtime_error("invalid lane item measurement");
  // Fixed edge totals are folded into the measured outer rectangle;
  // the wire format already includes them in min_* but not in width.
  if (n.values.contains("width")) p.limits.width = GridItemLimit{n.get("width") + dx};
  if (n.values.contains("height")) p.limits.height = GridItemLimit{n.get("height") + dy};
  if (n.values.contains("min_width")) p.limits.min_width = GridItemLimit{n.get("min_width")};
  if (n.values.contains("min_height")) p.limits.min_height = GridItemLimit{n.get("min_height")};
  if (n.values.contains("max_width")) p.limits.max_width = GridItemLimit{n.get("max_width")};
  if (n.values.contains("max_height")) p.limits.max_height = GridItemLimit{n.get("max_height")};
  if (n.values.contains("width_percent")) p.limits.width = GridItemLimit{dx, n.get("width_percent")};
  if (n.values.contains("height_percent")) p.limits.height = GridItemLimit{dy, n.get("height_percent")};
  if (n.get("vertical")) {
    if (!n.get("paint_label") || !p.writing_mode || *p.writing_mode == GridWritingMode::horizontal_tb)
      throw std::runtime_error("expected an orthogonal native label");
    const auto measured = [&](float inline_size) {
      const float h = n.get("height", inline_size);
      return Size{std::max(0.F, lane_vertical_block(n, h) + dx), std::max(0.F, h + dy)};
    };
    // The physical block contribution is updated at the chosen lane
    // height in measured_lane_flow; inline shrink-wrap starts on one line.
    const auto max = measured(n.get("max_content"));
    return {p, {max.width, measured(n.get("min_content")).height}, max};
  }
  const float block = lane_block(n, high);
  return {p, {low, block}, {high, block}};
}

inline std::string lane_item_tracks(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const bool cols = !b.get("lane_rows"), fit = b.get("lane_fit") != 0;
  const auto axis = cols ? "grid-template-columns" : "grid-template-rows";
  if (r.context.profile != GridCssProfile::lanes || r.boxes.size() < 2 ||
      (r.kind == "geometry" ? !fit : r.kind != "resolved" || r.property != axis) ||
      (fit && (!cols || r.boxes.size() != 2 || !b.values.contains("available_width"))))
    throw std::runtime_error("unexpected lanes item request");
  const float width = b.get("width", b.get("available_width", -1));
  if (width < 0) throw std::runtime_error("missing inline measurement constraint");
  GridLaneOptions options{cols, cols ? width : b.get("height")};
  options.intrinsic = fit || (!cols && !b.values.contains("height"));
  if (fit) options.maximum = width;
  if (!cols) options.stacking_extent = width;
  else if (b.values.contains("height")) options.stacking_extent = b.get("height");
  const auto grid = checked(parse_grid_template(css, r.context));
  std::vector<GridLaneBox> boxes;
  for (std::size_t i = 1; i < r.boxes.size(); ++i)
    boxes.push_back(measure_lane_item(r, r.boxes[i]));
  auto result = checked(layout_grid_lane_boxes(grid, boxes, options));
  // Native sizing supplies the stacking-axis width for rows and the
  // assigned lane width for columns. Rewrap Ahem or the adjacent floats
  // once at that width. Only the block contribution can change here.
  bool changed = false;
  for (std::size_t i = 0; i < boxes.size(); ++i) {
    const auto& item = r.boxes[i + 1];
    if (!item.values.contains("word_0")) continue;
    const float block = lane_block(item, result.sizes[i].width);
    changed |= block != boxes[i].max_content.height;
    boxes[i].min_content.height = boxes[i].max_content.height = block;
  }
  if (changed) result = checked(layout_grid_lane_boxes(grid, boxes, options));
  if (r.kind == "resolved") return result.lanes.tracks.resolved_css();

  const auto& n = r.boxes[1];
  GridElement root(grid);
  root.set_layout_bounds({{}, {result.lanes.grid_size, result.lanes.stacking_size}});
  auto child = std::make_unique<StyledElement>(style_for(n));
  configure(*child, n, boxes.front().placement);
  const auto& area = result.lanes.areas.front();
  const auto size = result.sizes.front();
  (void)child->layout({.constraints = {size, size}});
  child->place_layout({{area.grid_offset, area.stacking_offset}, size});
  root.children().push_back(std::move(child));
  return measured_bounds(root);
}

} // namespace grid_wpt
