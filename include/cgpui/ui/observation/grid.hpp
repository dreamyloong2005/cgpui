#pragma once

#include "cgpui/core/geometry.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace cgpui {

struct GridTrackSample {
  Rect bounds; // Window logical coordinates, before clipping or paint transforms.
  float separation_after = 0; // Signed distance to the next track, including distribution.
  bool collapsed = false;
};

struct GridAxisSample {
  bool horizontal = false;
  bool reversed = false;
  bool inherited = false;
  bool stacking = false; // Grid Lanes: no tracks on this axis.
  float gap = 0;
  int explicit_start = 0; // Zero-based index of the first explicit track.
  int explicit_count = 0;
  std::vector<GridTrackSample> tracks; // In logical order.
  std::vector<std::vector<std::string>> names; // Placement names, including inherited lines.
};

struct GridSample {
  std::size_t node = 0; // Index in the same FrameSample, not a routing id.
  Rect content;
  GridAxisSample columns, rows;
};

} // namespace cgpui
