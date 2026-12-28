#pragma once

#include "cgpui/ui/grid_track.hpp"

namespace cgpui {

// Opt-in Grid Level 3 style. A normal tolerance resolves against the
// element's own em, independent of the caller's logical coordinate scale.
enum class GridLaneDirection { normal, row, column };
enum class GridLaneDisplay { unspecified, block, inline_level };

struct GridLaneStyle {
  GridLaneDirection direction = GridLaneDirection::normal;
  bool track_reverse = false;
  bool fill_reverse = false;
  bool dense = false;
  GridTrack tolerance = GridTrack::auto_size();
  bool infinite = false;
  float em = 16;
  GridLaneDisplay display = GridLaneDisplay::unspecified;
};

} // namespace cgpui
