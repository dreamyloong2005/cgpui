#pragma once

#include "cgpui/ui/grid_layout.hpp"

#include <span>

namespace cgpui::grid_detail {

struct FragmentCuts {
  const GridUsedTracks& tracks;
  std::span<const GridBreak> points;
  float extent;
  bool monolithic, avoid_edges, lines;
  const GridBreaks& rules;
  std::size_t next = 0;
  struct Cut { float end, resume; bool forced = false; };
  Cut choose(float start, float room, float page);
};

} // namespace cgpui::grid_detail
