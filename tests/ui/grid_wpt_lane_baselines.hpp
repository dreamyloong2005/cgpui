#pragma once

#include "cgpui/ui/grid_lane_geometry.hpp"
#include "grid_wpt_bounds.hpp"
#include "grid_wpt_lanes_measurement.hpp"
#include "grid_wpt_style.hpp"

namespace grid_wpt {

// The host measures each native line at its resolved min-content width;
// the lane algorithm still chooses tracks, baseline groups and shims.
inline cgpui::GridLaneLayout lane_label_baselines(const cgpui::GridTemplate& grid,
    std::span<const Box> leaves, std::span<const cgpui::GridLaneBox> boxes,
    std::span<const cgpui::Size> sizes, cgpui::GridLaneOptions options) {
  using namespace cgpui;
  std::vector<GridLaneItem> items;
  for (std::size_t i = 0; i < boxes.size(); ++i) {
    const auto& n = leaves[i];
    const auto& p = boxes[i].placement;
    const float height = sizes[i].height;
    if (options.columns || !n.get("paint_label") || lane_dx(n) || lane_dy(n) ||
        p.limits.width_keyword != GridItemSizing::min_content ||
        height != lane_block(n, sizes[i].width))
      throw std::runtime_error("expected min-content baseline labels");
    GridLaneItem item{p, height, height, -1, sizes[i].width};
    if (p.align_self == GridAlign::baseline || p.align_self == GridAlign::last_baseline) {
      const PaintLabel label(n);
      const auto line = label.measure(label.text).line_metrics;
      const float step = n.get("line_height");
      const float baseline = line.baseline + (step - line.line_height) / 2;
      item.baseline = GridLaneBaseline{p.align_self == GridAlign::baseline ? baseline : step-baseline};
    }
    items.push_back(item);
  }
  return checked(layout_grid_lanes(grid, items, options));
}

// Supply physical text advances or generated inline-block dimensions.
// CGPUI computes the virtual track contributions and actual shims.
inline std::string lane_baseline_bounds(const Request& r, cgpui::GridElement& root,
                                        cgpui::GridLaneOptions options) {
  using namespace cgpui;
  const auto& grid = root.grid_template();
  const bool cols = options.columns;
  if (r.kind != "geometry" || !options.stacking_extent ||
      grid.writing_mode != GridWritingMode::horizontal_tb)
    throw std::runtime_error("expected horizontal baseline lane fixtures");
  std::vector<GridLaneItem> items;
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    const auto& n = r.boxes[i];
    if (n.values.contains("child_count") || (n.get("absolute") && i + 1 != r.boxes.size()))
      throw std::runtime_error("expected independent baseline leaves and one final area probe");
    auto p = checked(parse_grid_placement(n.css, r.context));
    GridLaneItem item{.placement = p};
    AnyElement child;
    if (n.values.contains("max_content")) {
      const auto self = cols ? p.justify_self : p.align_self;
      const auto defaults = cols ? grid.justify_items : grid.align_items;
      const bool last = (self == GridAlign::automatic ? defaults : self) == GridAlign::last_baseline;
      auto text = std::make_unique<AhemBox>(n, style_for(n));
      const float width = n.get("width", n.get("max_content")) + lane_dx(n);
      const Size size{width, lane_block(n, width)};
      (void)text->layout({.constraints = {size, size}});
      const auto baseline = text->grid_baseline(size, {}, last, cols);
      if (!baseline) throw std::runtime_error("missing baseline");
      item.stacking_size = cols ? size.height : size.width;
      item.min_content = item.max_content = cols ? size.width : size.height;
      const bool far = last != (cols && p.writing_mode == GridWritingMode::vertical_rl);
      item.baseline = GridLaneBaseline{far ? item.max_content - *baseline : *baseline,
                                       cols ? lane_dx(n) : lane_dy(n)};
      child = std::move(text);
    } else {
      if (!n.get("absolute") && (cols || p.align_self != GridAlign::normal ||
          n.get("height_percent") != 100 || !n.values.contains("width")))
        throw std::runtime_error("expected a full-track height measurement");
      item.stacking_size = n.get("width");
      child = std::make_unique<StyledElement>(style_for(n));
    }
    configure(*child, n, p);
    root.children().push_back(std::move(child));
    if (!n.get("absolute")) items.push_back(item);
  }
  const auto layout = checked(layout_grid_lanes(grid, items, options));
  const Size root_size = cols ? Size{layout.grid_size, layout.stacking_extent}
                              : Size{layout.stacking_extent, layout.grid_size};
  root.set_layout_bounds({{}, root_size});
  for (std::size_t i = 0; i < root.children().size(); ++i) {
    const auto& child = root.children()[i];
    Rect bounds;
    if (i == items.size()) {
      bounds = checked(grid_lane_containing_block(grid, layout, child->grid_placement()));
    } else {
      const auto& item = items[i];
      const float breadth = item.baseline ? item.max_content : layout.areas.at(i).grid_size;
      const Size size = cols ? Size{breadth, item.stacking_size} : Size{item.stacking_size, breadth};
      bounds = checked(grid_lane_margin_box(grid, layout, i, item.placement, size));
    }
    (void)child->layout({.constraints = {bounds.size, bounds.size}});
    child->place_layout(bounds);
  }
  return measured_bounds(root);
}

} // namespace grid_wpt
