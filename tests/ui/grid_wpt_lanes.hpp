#pragma once

#include "grid_wpt_protocol.hpp"
#include "grid_wpt_lanes_harness.hpp"
#include "cgpui/ui/grid_lanes.hpp"

#include <algorithm>

namespace grid_wpt {

// Legacy CSSOM fixtures contain empty, fixed-size children.
inline std::string lane_tracks(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  if (b.get("lane_probe")) return lane_probe(r, css);
  const bool columns = !b.get("lane_rows");
  const auto* key = columns ? "width" : "height";
  const bool intrinsic = b.get("lane_intrinsic") != 0;
  if ((r.kind != "resolved" && r.kind != "crash") || b.values.contains(key) == intrinsic ||
      (r.kind == "resolved" && intrinsic) ||
      r.property != (columns ? "grid-template-columns" : "grid-template-rows"))
    throw std::runtime_error("unsupported grid lanes read");
  const auto size = [](const Box& box, std::string axis) {
    const auto lower = box.get("min_" + axis);
    return std::clamp(box.get(axis), lower, std::max(lower, box.get("max_" + axis, 1e9F)));
  };
  std::vector<GridLaneItem> items;
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    const auto& child = r.boxes[i];
    if (!child.values.contains(key) || child.values.contains("max_content") ||
        child.values.contains("child_count"))
      throw std::runtime_error("expected a fixed-size lane item");
    const float length = size(child, key);
    items.push_back({checked(parse_grid_placement(child.css, r.context)), length, length, length,
                     size(child, columns ? "height" : "width")});
  }
  const auto grid = checked(parse_grid_template(css, r.context));
  if (r.kind == "crash") {
    const auto& groups = columns ? grid.column_repeats : grid.row_repeats;
    if (!items.empty() || std::ranges::none_of(groups, [](const GridRepeat& group) {
          return group.mode != GridTrack::Repeat::fixed && !group.tracks.empty();
        }))
      throw std::runtime_error("expected an empty auto-repeat lane trigger");
  }
  GridLaneOptions options{.columns=columns, .available=size(b, key), .intrinsic=intrinsic};
  return checked(layout_grid_lanes(grid, items, options)).tracks.resolved_css();
}

} // namespace grid_wpt
