#pragma once

#include "grid_wpt_lane_line.hpp"
#include "grid_wpt_lane_baseline_hidden.hpp"
#include "cgpui/ui/element_grid.hpp"

namespace grid_wpt {

// Each nested Grid participates on the parent's actual chosen tracks.
// Do not flatten descendants into independent lane items or precompute
// their baseline offsets from a separately laid-out subgrid.
inline cgpui::AnyElement baseline_subject(const Request& r, std::size_t& next, unsigned depth = 0) {
  using namespace cgpui;
  const auto& box = r.boxes.at(next++);
  AnyElement node;
  if (box.values.contains("child_count")) {
    const auto t = checked(parse_grid_template(box.tracks, r.context));
    const float count = box.get("child_count");
    if (depth >= 4 || t.shares_axis(true) == t.shares_axis(false) ||
        count < 1 || count > 20 || count != std::floor(count))
      throw std::runtime_error("invalid baseline subgrid");
    auto grid = std::make_unique<GridElement>(t, StyleState{.base=style_for(box)});
    for (int i = 0; i < count; ++i)
      grid->children().push_back(baseline_subject(r, next, depth+1));
    node = std::move(grid);
  } else if (box.get("hidden_block")) {
    node = std::make_unique<LaneHiddenLine>(box);
  } else if (box.values.contains("baseline_y") || box.get("ahem_block")) {
    node = std::make_unique<AhemBox>(box, style_for(box));
  } else {
    node = std::make_unique<LaneLine>(box);
  }
  configure(*node, box, checked(parse_grid_placement(box.css, r.context)));
  return node;
}

} // namespace grid_wpt
