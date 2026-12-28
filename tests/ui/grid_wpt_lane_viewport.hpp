#pragma once

#include "grid_wpt_style.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/element_grid.hpp"

#include <cmath>

namespace grid_wpt {

inline std::string lane_viewport(const Request& r) {
  using namespace cgpui;
  if (r.context.profile != GridCssProfile::lanes)
    throw std::runtime_error("expected Grid Lanes display");
  const auto& b = r.boxes.front();
  GridElement root(checked(parse_grid_template(r.css, r.context)), {.base=style_for(b)});
  const auto& grid = root.grid_template();
  if (!grid.lanes || grid.lanes->display != GridLaneDisplay::block)
    throw std::runtime_error("missing lane container");
  if (r.property == "lane-viewport-direction") {
    if (r.boxes.size() != 1 || r.to.empty()) throw std::runtime_error("invalid direction probe");
    const auto first = checked(layout_grid_lanes(grid, {}, {.intrinsic=true}));
    root.set_grid_template(checked(parse_grid_template(r.css + ";" + r.to, r.context)));
    const auto second = checked(layout_grid_lanes(root.grid_template(), {}, {.intrinsic=true}));
    if (!first.columns || second.columns) throw std::runtime_error("track direction did not change");
    return first.tracks.resolved_css() + "\x1e" + second.tracks.resolved_css();
  }
  const bool width = !b.get("lane_grid_y");
  const std::string key = width ? "width" : "height";
  const std::string cross = width ? "height" : "width";
  if (!b.values.contains(key) || !b.values.contains(cross) || r.boxes.size() < 2)
    throw std::runtime_error("expected definite scrolling container");
  GridLaneOptions options{.available=b.get(key), .stacking_extent=b.get(cross)};
  std::vector<GridLaneItem> items;
  std::vector<std::optional<float>> sizes;
  std::optional<GridPlacement> absolute;
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    const auto& n = r.boxes[i];
    const auto placement = checked(parse_grid_placement(n.css, r.context));
    if (n.get("absolute")) {
      if (absolute || !n.get("zero_insets")) throw std::runtime_error("unexpected positioned item");
      absolute = placement;
      continue;
    }
    const auto m = style_for(n).margin;
    const float along = width ? m.left + m.right : m.top + m.bottom;
    const float other = width ? m.top + m.bottom : m.left + m.right;
    if (!n.values.contains(cross)) throw std::runtime_error("expected a definite stack length");
    const float length = n.get(key) + along;
    items.push_back({placement, length, length, length, n.get(cross) + other});
    sizes.push_back(n.values.contains(key) ? std::optional(length) : std::nullopt);
  }
  const auto result = checked(layout_grid_lanes(grid, items, options));
  if (width != (result.columns == (grid.writing_mode == GridWritingMode::horizontal_tb)))
    throw std::runtime_error("measurements and grid orientation disagree");
  const auto pad = root.style().padding;
  std::ostringstream out;
  if (r.property == "lane-viewport-position" && absolute) {
    const auto area = checked(grid_lane_containing_block(grid, result, *absolute, pad));
    out << std::lround(area.origin.y + pad.top) << ' ' << std::lround(area.size.height);
  } else {
    if (r.property != "lane-viewport-scroll" || absolute)
      throw std::runtime_error("unexpected lane viewport property");
    std::vector<Rect> boxes;
    for (std::size_t i = 0; i < items.size(); ++i) {
      const float size = sizes[i].value_or(result.areas[i].grid_size);
      const float stack = items[i].stacking_size;
      const Size outer = width ? Size{size, stack} : Size{stack, size};
      boxes.push_back(checked(grid_lane_margin_box(grid, result, i, items[i].placement, outer)));
    }
    const auto scroll = grid_lane_scroll_size(grid, result, pad, boxes);
    out << std::lround(scroll.width) << ' ' << std::lround(scroll.height);
  }
  return out.str();
}

} // namespace grid_wpt
