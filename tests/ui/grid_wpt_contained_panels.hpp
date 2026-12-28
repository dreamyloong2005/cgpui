#pragma once

#include "cgpui/ui/grid_lane_containment.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "grid_wpt_contained_paint.hpp"
#include "grid_wpt_lanes_measurement.hpp"
#include "grid_wpt_style.hpp"

namespace grid_wpt {

inline cgpui::Style contained_style(const Box& b) {
  auto style = style_for(b);
  style.border_radius = cgpui::BorderRadii::all(b.get("radius"));
  style.opacity = b.get("opacity", 1);
  return style;
}

inline std::string contained_panel(const Request& r, const std::string& css) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() > 65)
    throw std::runtime_error("unexpected contained panel request");
  const auto& b = r.boxes.front();
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=contained_style(b)});
  const auto& grid = root.grid_template();
  const auto& e = root.style().border_width;
  const auto& p = root.style().padding;
  const float dx = e.left + p.left + e.right + p.right;
  const float dy = e.top + p.top + e.bottom + p.bottom;
  const bool vertical = grid.writing_mode != GridWritingMode::horizontal_tb;
  const bool columns = !b.get("lane_rows");
  const bool horizontal = columns != vertical;
  if (vertical && r.boxes.size() != 1) throw std::runtime_error("unexpected vertical descendants");
  std::vector<GridLaneItem> items;
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    auto n = r.boxes[i];
    const auto style = contained_style(n);
    if (n.get("paint_label")) {
      measure_paint_label(n);
      root.children().push_back(std::make_unique<AhemBox>(n, style));
    } else root.children().push_back(std::make_unique<StyledElement>(style));
    if (r.context.profile == GridCssProfile::lanes)
      items.push_back(lane_contribution(b, n, {}, horizontal));
  }
  const auto length = [&](const std::string& field) -> std::optional<float> {
    if (!b.values.contains(field)) return {};
    return b.get(field);
  };
  if (r.context.profile != GridCssProfile::lanes) {
    // Ordinary Grid supplies the independent reference. Definite physical
    // inner overrides replace only an otherwise intrinsic contained axis.
    LayoutInput input;
    auto& lo = input.constraints.min_size;
    auto& hi = input.constraints.max_size;
    // Positive specified sizes belong to Style, so min/max clamping
    // still runs. An explicit zero needs a tight zero-content constraint.
    if (auto w = length("width"); w ? *w == 0 : (w = length("inner_width")).has_value())
      lo.width = hi.width = *w + dx;
    if (auto h = length("height"); h ? *h == 0 : (h = length("inner_height")).has_value())
      lo.height = hi.height = *h + dy;
    (void)root.layout_grid(input);
    return contained_paint(root);
  }
  if (!grid.lanes || !grid.containment.contains_size(true))
    throw std::runtime_error("expected contained Grid Lanes");
  const auto breadth = length(horizontal ? "width" : "height");
  GridLaneOptions options{.columns=columns, .available=breadth.value_or(0), .intrinsic=!breadth};
  options.stacking_extent = length(horizontal ? "height" : "width");
  if (horizontal) {
    if (auto v = length("min_width")) options.minimum = std::max(0.F, *v-dx);
    if (auto v = length("max_width")) options.maximum = std::max(0.F, *v-dx);
  }
  const auto result = checked(layout_size_contained_grid_lanes(
      grid, items, options, {.width=length("inner_width"), .height=length("inner_height")}));
  if (result.columns != columns) throw std::runtime_error("unexpected contained lane direction");
  const float w = horizontal ? result.grid_size : result.stacking_extent;
  const float h = horizontal ? result.stacking_extent : result.grid_size;
  root.place_layout({{}, {w+dx, h+dy}});
  for (std::size_t i = 0; i < items.size(); ++i) {
    const auto& area = result.areas[i];
    const auto& n = r.boxes[i+1];
    const float x = horizontal ? n.get("width", area.grid_size-lane_dx(n)) + lane_dx(n) : area.stacking_size;
    const float y = horizontal ? area.stacking_size : n.get("height", area.grid_size-lane_dy(n)) + lane_dy(n);
    (void)checked(place_grid_lane_item(grid, result, i, *root.children()[i], {x, y},
                                      {e.left+p.left, e.top+p.top}));
  }
  return contained_paint(root);
}

} // namespace grid_wpt
