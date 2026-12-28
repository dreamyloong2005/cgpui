#pragma once

#include "grid_wpt_lane_line.hpp"
#include "cgpui/ui/grid_lane_container_baseline.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/element_grid.hpp"

namespace grid_wpt {

struct LaneTile {
  cgpui::Size size;
  std::optional<float> first, last;
};

inline LaneTile lane_tile(cgpui::GridElement& root, const Box& frame) {
  using namespace cgpui;
  const auto& t = root.grid_template();
  const bool horizontal = t.writing_mode == GridWritingMode::horizontal_tb;
  const bool central = !horizontal && t.text_orientation != GridTextOrientation::sideways;
  const bool cols = !frame.get("lane_rows"), x = horizontal == cols;
  const char* axis = x ? "width" : "height";
  const char* cross = x ? "height" : "width";
  GridLaneOptions options{.columns=cols, .available=frame.get(axis),
                          .intrinsic=!frame.values.contains(axis)};
  if (frame.values.contains(cross)) options.stacking_extent = frame.get(cross);
  std::vector<GridLaneItem> items;
  std::vector<Size> sizes;
  for (const auto& child : root.children()) {
    auto& line = dynamic_cast<LaneLine&>(*child);
    const auto& p = line.grid_placement();
    const auto& b = line.b;
    const auto size = line.layout({}).size;
    sizes.push_back(size);
    const auto extent = x ? size.width : size.height;
    const auto stack = x ? size.height + b.get("outside_top") + b.get("outside_bottom") : size.width;
    GridLaneItem item{p, extent, extent, -1, stack};
    const auto own = cols ? p.justify_self : p.align_self;
    const auto align = own != GridAlign::automatic ? own : cols ? t.justify_items : t.align_items;
    if (align == GridAlign::baseline || align == GridAlign::last_baseline) {
      const bool last = align == GridAlign::last_baseline;
      const auto natural = line.grid_baseline(size, {}, last, x);
      const bool reversed = cols ? t.rtl : t.writing_mode == GridWritingMode::vertical_rl;
      const bool far = natural && x ? b.get("vertical_rl") != 0 : reversed;
      const float at = natural.value_or(line.synthesized(size, x, central));
      const bool cyclic = b.values.contains(x ? "width_percent" : "height_percent") && (!natural || last);
      if (!cyclic) item.baseline = GridLaneBaseline{last != far ? extent-at : at,
                                                   x ? lane_dx(b) : lane_dy(b)};
    }
    items.push_back(item);
  }
  auto layout = checked(layout_grid_lanes(t, items, options));
  if (layout.columns != cols) throw std::runtime_error("unexpected baseline lane orientation");
  // A synthesized inline-axis baseline uses the fit-content size at
  // the resolved width of its fixed track, not the unwrapped line.
  bool remeasure = false;
  for (std::size_t i = 0; i < items.size(); ++i) {
    auto& item = items[i];
    auto& line = dynamic_cast<LaneLine&>(*root.children()[i]);
    if (!item.baseline || line.b.values.contains(axis) || x == bool(line.b.get("vertical"))) continue;
    const auto minimum = x ? line.grid_min_content_width({}) : line.grid_min_content_height({}).value();
    auto& extent = x ? sizes[i].width : sizes[i].height;
    const auto fit = std::clamp(layout.areas[i].grid_size, std::min(extent, minimum), extent);
    const auto own = cols ? item.placement.justify_self : item.placement.align_self;
    const auto a = own == GridAlign::automatic ? (cols ? t.justify_items : t.align_items) : own;
    const bool far = (a == GridAlign::last_baseline) !=
                     (cols ? t.rtl : t.writing_mode == GridWritingMode::vertical_rl);
    if ((central || x == far) && fit != extent) {
      item.baseline->distance += (fit-extent) * (central ? .5F : 1.F);
      remeasure = true;
    }
  }
  if (remeasure) layout = checked(layout_grid_lanes(t, items, options));
  std::vector<GridLaneStackingBaselines> metrics;
  std::vector<float> fallback;
  const auto& e = root.style().border_width;
  for (std::size_t i = 0; i < items.size(); ++i) {
    auto& leaf = dynamic_cast<LaneLine&>(*root.children()[i]);
    const auto& b = leaf.b;
    auto& size = sizes[i];
    const auto& p = items[i].placement;
    const auto& area = layout.areas.at(i);
    auto& extent = x ? size.width : size.height;
    const auto own = cols ? p.justify_self : p.align_self;
    const auto align = own != GridAlign::automatic ? own : cols ? t.justify_items : t.align_items;
    const auto percent = x ? "width_percent" : "height_percent";
    if (b.values.contains(percent)) extent = area.grid_size*b.get(percent)/100;
    else if (!b.values.contains(axis)) {
      if (align == GridAlign::normal || align == GridAlign::stretch) extent = area.grid_size;
      else if (x && !b.get("vertical")) {
        const auto minimum = leaf.grid_min_content_width({});
        extent = std::clamp(area.grid_size, std::min(extent, minimum), extent);
      } else if (!x && b.get("vertical")) {
        const auto minimum = leaf.grid_min_content_height({}).value();
        extent = std::clamp(area.grid_size, std::min(extent, minimum), extent);
      }
    }
    (void)checked(place_grid_lane_item(t, layout, i, leaf, size, {e.left, e.top+b.get("outside_top")}));
    if (horizontal && cols) {
      const auto measure = [&](bool last) {
        auto baseline = leaf.grid_baseline(size, {}, last, false);
        if (baseline) *baseline += b.get("outside_top");
        return baseline;
      };
      metrics.push_back({measure(false), measure(true)});
      fallback.push_back(b.get("outside_top")+size.height-leaf.style().margin.bottom);
    }
  }
  const auto& padding = root.style().padding;
  LaneTile tile{{(x ? layout.grid_size : layout.stacking_extent)+e.left+e.right+padding.left+padding.right,
                 (x ? layout.stacking_extent : layout.grid_size)+e.top+e.bottom+padding.top+padding.bottom}};
  if (horizontal && cols) {
    const auto result = checked(grid_lane_stacking_baselines(layout, metrics, fallback));
    if (result.first) tile.first = e.top + *result.first;
    if (result.last) tile.last = e.top + *result.last;
  }
  root.set_layout_bounds({{}, tile.size});
  return tile;
}

inline LaneTile layout_baseline_grid(cgpui::GridElement& root, const Box& frame) {
  if (root.grid_template().lanes && !frame.get("baseline_tree") && !frame.get("native_baselines"))
    return lane_tile(root, frame);
  const auto used = root.layout_grid({});
  if (frame.get("baseline_tree") && used.subgrids.empty())
    throw std::runtime_error("missing shared baseline track allocation");
  return {used.box.size, root.block_baseline(false), root.block_baseline(true)};
}

} // namespace grid_wpt
