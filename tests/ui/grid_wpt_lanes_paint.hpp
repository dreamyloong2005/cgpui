#pragma once

#include "grid_wpt_lanes.hpp"
#include "grid_wpt_frame.hpp"
#include "grid_wpt_paused_tracks.hpp"
#include "grid_wpt_relayout_size.hpp"
#include "grid_wpt_lane_flow.hpp"
#include "grid_wpt_lane_placement.hpp"
#include "grid_wpt_lane_minmax_image.hpp"
#include "grid_wpt_lane_page_scroll.hpp"
#include "grid_wpt_style.hpp"
#include "grid_wpt_bounds.hpp"
#include "grid_wpt_lanes_measurement.hpp"
#include "grid_wpt_lane_baselines.hpp"
#include "grid_wpt_lane_fixed.hpp"
#include "grid_wpt_lane_intrinsic.hpp"
#include "grid_wpt_track_frame.hpp"
#include "cgpui/ui/grid_lane_subgrid.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include <limits>

namespace grid_wpt {

// The host supplies intrinsic contributions from fixed boxes and Ahem
// advances. Grid track sizing, placement and stacking belong to CGPUI.
inline std::string lane_layout(const Request& r, const std::string& css,
    cgpui::AnyElement (*build)(const Request&, std::size_t&, Images&)) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const bool cols = !b.get("lane_rows");
  GridElement root(paint_template(r, css), {.base = style_for(b)});
  const auto mode = root.grid_template().writing_mode;
  const bool horizontal = cols == (mode == GridWritingMode::horizontal_tb);
  const std::string axis = horizontal ? "width" : "height";
  if (b.values.contains(axis) == bool(b.get("lane_intrinsic")) || r.boxes.size() > 129)
    throw std::runtime_error("expected a single lane sizing mode and at most 128 children");
  GridLaneOptions options{cols, b.get(axis), b.get("lane_tolerance", r.context.em),
                          b.get("lane_dense") != 0, b.get("lane_reverse") != 0,
                          b.get("lane_intrinsic") != 0};
  configure(root, b, {});
  const auto& edge = root.style().border_width;
  const float frame_x = lane_dx(b) + edge.left + edge.right;
  const float frame_y = lane_dy(b) + edge.top + edge.bottom;
  const auto limit = [&](const std::string& key) -> std::optional<float> {
    if (!b.values.contains(key)) return {};
    return std::max(0.F, b.get(key) - (horizontal ? frame_x : frame_y));
  };
  options.minimum = limit("min_" + axis);
  options.maximum = limit("max_" + axis);
  const std::string cross = horizontal ? "height" : "width";
  if (b.values.contains(cross)) options.stacking_extent = b.get(cross);
  if (b.get("lane_baselines")) return lane_baseline_bounds(r, root, options);
  if (b.get("lane_fixed_content")) return lane_fixed(r, root, options, frame_x, frame_y);
  Images images;
  if (b.get("lane_minmax_image")) {
    for (std::size_t i = 1; i < r.boxes.size();) root.children().push_back(build(r, i, images));
    return lane_minmax_image(r, root, images, options);
  }
  if (b.get("lane_nested_rows") || b.get("lane_nested_columns")) {
    if (r.kind != "reftest" || horizontal != cols || cols != bool(b.get("lane_nested_columns")))
      throw std::runtime_error("expected shared lane axis");
    for (std::size_t i = 1; i < r.boxes.size();) root.children().push_back(build(r, i, images));
    const IntrinsicLanes tree(r);
    if (r.property == "lane-track-update") {
      if (!cols || !r.to.starts_with("grid-template-columns:") || r.to.contains(';'))
        throw std::runtime_error("expected a single column assignment");
      tree.measure(root, 0, options);
      root.set_grid_template(checked(parse_grid_template(css + ";" + r.to, r.context)));
    }
    tree.measure(root, 0, options);
    return framed_paint(r, root, images);
  }
  std::vector<GridLaneItem> items;
  std::vector<GridLaneSubgrid> nested;
  std::vector<Box> leaves;
  auto tree = r;
  tree.context.profile = GridCssProfile::non_lanes;
  for (std::size_t index = 1; index < tree.boxes.size();) {
    auto& n = tree.boxes[index];
    if (n.values.contains("label_0")) {
      if (r.kind != "geometry") throw std::runtime_error("unexpected paint label");
      measure_lane_label(n);
    }
    if (n.get("absolute") || (!b.get("lane_flow") && n.values.contains(cross + "_percent")))
      throw std::runtime_error("unexpected grid-lanes paint leaf");
    const auto& child = root.children().emplace_back(build(tree, index, images));
    if (n.get("paint_label")) measure_paint_label(n);
    const auto p = child->grid_placement();
    leaves.push_back(n);
    if (const auto* grid = dynamic_cast<const GridElement*>(child.get())) {
      const auto& t = grid->grid_template();
      const bool local = horizontal == (t.writing_mode == GridWritingMode::horizontal_tb);
      if (!(local ? t.subgrid_columns : t.subgrid_rows) || r.kind != "reftest")
        throw std::runtime_error("expected a painted shared axis");
      // A row lanes item shrink-wraps in the stacking axis. The
      // available width bounds both measurement and final layout.
      LayoutInput input;
      if (!horizontal && options.stacking_extent)
        input.constraints.max_size.width = *options.stacking_extent;
      nested.push_back({items.size(), *grid, input});
      items.push_back({p});
      continue;
    }
    if (is_image_box(n)) {
      items.push_back(lane_image_contribution(n, p, axis, horizontal));
      continue;
    }
    if (n.get("missing_image") && (!horizontal || n.get("width_percent") != 100 ||
        !p.aspect_ratio || p.aspect_ratio->width <= 0 || p.aspect_ratio->height <= 0))
      throw std::runtime_error("missing intrinsic fallback ratio");
    items.push_back(lane_contribution(b, n, p, horizontal));
    if (!n.values.contains(cross))
      items.back().stacking_maximum = n.get("max_" + cross, std::numeric_limits<float>::max());
  }

  if (r.property == "lane-width-update") return resize_lane_width(root, r, leaves);
  if (r.property == "lane-tolerance-ratio") return lane_ratio_panel(root, r, items, options);
  if (r.property == "nested-item-size") {
    if (nested.size() != 1) throw std::runtime_error("expected one shared lane child");
    (void)checked(layout_grid_lane_subgrids(root.grid_template(), items, options, nested));
    resize_terminal_item(root, r);
  }
  std::optional<GridLayout> snapshot;
  if (r.property == "track-frame") {
    if (b.get("lane_flow")) throw std::runtime_error("missing shared lane child");
    snapshot.emplace();
  }
  const auto result = b.get("lane_flow")
      ? measured_lane_flow(root, tree, leaves, options)
      : mixed_lane_flow(root, items, nested, leaves, options, horizontal, snapshot ? &*snapshot : nullptr);
  const float length = b.get(cross, result.stacking_size) + (horizontal ? frame_y : frame_x);
  const float stack = std::max(b.get("min_" + cross), std::min(length, b.get("max_" + cross, length)));
  const Size size = horizontal ? Size{result.grid_size + frame_x, stack} : Size{stack, result.grid_size + frame_y};
  root.place_layout({{}, size});
  for (const auto& item : root.children())
    item->offset_layout({edge.left + root.style().padding.left, edge.top + root.style().padding.top});
  root.offset_layout({b.get("shift_x"), b.get("shift_y")});
  if (snapshot) return track_frame(r, root, images, *snapshot, &result.tracks);
  if (r.property == "lane-page-scroll") return lane_page_scroll(r, root, result, images);
  if (r.property == "lane-blank") return measured_bounds(root) + " | " + framed_paint(r, root, images);
  return r.kind == "geometry" ? measured_bounds(root) : framed_paint(r, root, images);
}

} // namespace grid_wpt
