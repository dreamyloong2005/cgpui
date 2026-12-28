#pragma once

#include "grid_wpt_lanes.hpp"
#include "grid_wpt_lane_subgrid.hpp"
#include "grid_wpt_lane_feedback.hpp"
#include "grid_wpt_lane_flex.hpp"
#include "grid_wpt_lane_items.hpp"
#include "grid_wpt_lane_edit.hpp"
#include "grid_wpt_lane_list.hpp"
#include "grid_wpt_lane_containment.hpp"
#include "grid_wpt_lane_writing.hpp"
#include "grid_wpt_lane_images.hpp"
#include "grid_wpt_lane_gap.hpp"
#include "grid_wpt_lane_repeat.hpp"
#include "grid_wpt_lane_baseline_panel.hpp"
#include "grid_wpt_lane_baseline_query.hpp"
#include "grid_wpt_lane_crashes.hpp"
#include "grid_wpt_lanes_paint.hpp"

namespace grid_wpt {

inline std::string lane_host(const Request& r, const std::string& source,
    cgpui::AnyElement (*build)(const Request&, std::size_t&, Images&)) {
  const auto& b = r.boxes.front();
  if (b.get("inherit_column_gap")) return inherited_column_gap(r, source, build);
  if (r.property == "lane-edit") return lane_edit(r, source, build);
  if (r.kind == "crash" && (r.property.starts_with("lane-") || r.property == "bound-template"))
    return lane_crash(r);
  if (b.get("lane_items")) return lane_item_tracks(r, source);
  if (b.get("lane_flex")) return lane_flex_bounds(r, source);
  if (b.get("lane_list")) return lane_list_bounds(r, source);
  if (b.get("lane_containment")) return lane_containment(r, source);
  if (b.get("lane_writing")) return lane_writing_frame(r, source);
  if (b.get("lane_images")) return lane_images(r, source);
  if (r.property == "lane-repeat") return lane_repeat(r, source);
  if (r.property == "lane-baseline") return lane_baseline_panel(r, source);
  if (r.property == "lane-baseline-query") return lane_baseline_query(r, source);
  if (b.get("lane_subgrid")) return lane_subgrid_tracks(r, source);
  if (b.get("lane_feedback")) return lane_feedback(r, source, build);
  return r.kind == "reftest" || r.kind == "geometry" ? lane_layout(r, source, build) : lane_tracks(r, source);
}

} // namespace grid_wpt
