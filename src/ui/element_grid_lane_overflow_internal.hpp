#pragma once

#include "cgpui/ui/grid_lanes.hpp"

namespace cgpui::grid_detail {

struct Axis;
struct ScrollOrigin { bool right, bottom; };

[[nodiscard]] ScrollOrigin scroll_origin(const GridTemplate& grid);
void fit_lane_tracks(Axis& axis, float size, const GridLaneOptions& options);

} // namespace cgpui::grid_detail
