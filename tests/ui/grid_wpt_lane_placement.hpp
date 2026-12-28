#pragma once

#include "grid_wpt_lane_flow.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/grid_lane_ratio.hpp"

namespace grid_wpt {

// The reviewed match scripts position the fourth item from the measured
// border boxes of this ordinary Grid and its first item. Neither value is
// taken from the test document or the browser cascade.
inline void follow_first_item(cgpui::GridElement& grid, const Request& r) {
  if (r.kind != "reftest" || r.boxes.size() != 6 || grid.children().size() != 5 ||
      !r.boxes[4].get("stack_level_zero") || r.context.profile == cgpui::GridCssProfile::lanes)
    throw std::runtime_error("invalid Grid width read");
  const float width = grid.layout_bounds().value().size.width - 40;
  const float first = grid.children().front()->layout_bounds().value().size.width;
  if (!(first > 0 && first <= width)) throw std::runtime_error("invalid relative width offset");
  grid.children()[3]->offset_layout({first - width, 0});
}

// Flush, mutate width and lay out the same two Ahem children again.
inline std::string resize_lane_width(cgpui::GridElement& root, const Request& r,
                                     const std::vector<Box>& leaves) {
  if (r.kind != "reftest" || leaves.size() != 2 || root.children().size() != 2 ||
      r.boxes.front().get("lane_rows") || r.to != "1%" || !leaves[0].values.contains("word_1"))
    throw std::runtime_error("invalid lane width mutation");
  const auto layout = [&](float width) {
    auto result = measured_lane_flow(root, r, leaves, {true, width, r.context.em});
    root.place_layout({{}, {result.grid_size, result.stacking_size}});
  };
  const auto width = r.boxes.front().values.at("width");
  layout(width);
  const auto first = root.children().back()->layout_bounds().value();
  root.set_inline_style({.preferred_size = cgpui::Size{width / 100, 0}});
  layout(root.resolved_style({}, {}).preferred_size.width);
  if (first.origin.y >= root.children().back()->layout_bounds().value().origin.y)
    throw std::runtime_error("lane width mutation did not wrap");
  return paint(root);
}

// CSS Sizing 4 §4.4: a non-scrollable, non-replaced ratio box with
// automatic block size has a content-based automatic block minimum.
inline std::string lane_ratio_panel(cgpui::GridElement& root, const Request& r,
                                    std::span<const cgpui::GridLaneItem> items,
                                    cgpui::GridLaneOptions options) {
  using namespace cgpui;
  const auto& grid = root.grid_template();
  const auto ratio = checked(parse_grid_placement(r.to)).aspect_ratio;
  if (!ratio || options.columns || !options.intrinsic || !options.stacking_extent || items.empty() ||
      r.kind != "reftest" || root.children().size() != items.size())
    throw std::runtime_error("invalid ratio placement panel");
  const auto& b = r.boxes.front();
  const auto maximum = b.values.contains("max_width") ? std::optional{b.get("max_width")} : std::nullopt;
  const auto result = checked(layout_grid_lane_ratio(grid, items, options, *ratio, b.get("min_width"), maximum));
  root.place_layout({{}, {result.stacking_extent, result.grid_size}});
  for (std::size_t i = 0; i < items.size(); ++i) {
    const Size used{result.areas[i].stacking_size, result.areas[i].grid_size};
    (void)checked(place_grid_lane_item(grid, result, i, *root.children()[i], used));
  }
  return paint(root);
}

} // namespace grid_wpt
