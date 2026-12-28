#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_lane_subgrid.hpp"

namespace grid_wpt {

inline std::string lane_subgrid_tracks(const Request& r, const std::string& source) {
  using namespace cgpui;
  if (r.kind != "resolved" || r.context.profile != GridCssProfile::non_lanes ||
      r.boxes.size() != 2 || !r.boxes[1].values.empty() ||
      (r.property != "grid-template-columns" && r.property != "grid-template-rows"))
    throw std::runtime_error("unexpected nested grid lanes getter");
  auto context = r.context;
  context.profile = GridCssProfile::lanes;
  const auto parent = checked(parse_grid_template(r.boxes[0].tracks, context));
  const GridLaneItem items[]{{checked(parse_grid_placement(r.boxes[1].css, r.context))}};
  const GridElement child(checked(parse_grid_template(source, r.context)));
  const GridLaneSubgrid children[]{{0, child}};
  GridLaneOptions options{.columns = !r.boxes[0].get("lane_rows"), .intrinsic = true};
  const auto result = checked(layout_grid_lane_subgrids(parent, items, options, children));
  const auto& used = result.children.at(0);
  return (r.property == "grid-template-columns" ? used.columns : used.rows).resolved_css();
}

} // namespace grid_wpt
