#pragma once

#include "cgpui/ui/grid_template.hpp"

namespace cgpui::grid_detail {

// After repeat(), the parser stores ordinary tracks as one-copy groups.
// Explicit repeat(1, ...) retains its line slots even if they are unnamed.
constexpr bool ordinary_track(const GridRepeat& group) {
  return group.names.empty() && group.mode == GridTrack::Repeat::fixed &&
         group.count == 1 && group.tracks.size() == 1;
}

} // namespace cgpui::grid_detail
