#pragma once

#include "cgpui/ui/grid_layout.hpp"
#include <span>

namespace cgpui {

struct GridLaneBaseline {
  float distance; // signed from the item's outer start (first) or end (last)
  float outer_floor = 0; // non-content edges for §6.6 minimum clamping
};

// Grid 3: outer contributions on the grid axis, signed outer size on the stacking axis.
struct GridLaneItem {
  GridPlacement placement;
  float min_content = 0;
  float max_content = 0;
  float minimum = -1; // automatic minimum
  float stacking_size = 0;
  std::optional<GridLaneBaseline> baseline; // measured, grid-axis alignment only
  std::optional<float> stacking_maximum; // maximum outer size after stretch
  float outer_floor = 0; // non-compressible edges of an automatic grid-axis minimum
};

enum class GridLaneLastEdge { content_box, occupied_range };
struct GridLaneOptions {
  bool columns = true;
  float available = 0; // definite grid-axis content size
  float fit_tolerance = 0;
  bool dense = false;
  bool track_reverse = false;
  bool intrinsic = false; // use content contributions instead of available
  std::optional<float> minimum; // grid-axis content box limits
  std::optional<float> maximum;
  bool fill_reverse = false;
  std::optional<float> stacking_extent; // definite content size for reversal and percentage gaps
  GridLaneLastEdge last_edge = GridLaneLastEdge::content_box; // occupied_range for the Level 3 editor's draft
  GridLayoutHost host = GridLayoutHost::normal;
};

struct GridLaneArea {
  int track = 0; // zero-based, including leading implicit tracks
  int span = 1;
  float grid_offset = 0;
  float grid_size = 0;
  float stacking_offset = 0;
  bool automatic = false; // auto placement cannot inherit parent line names
  std::optional<float> baseline_shift; // inward from alignment edge; absent without a group
  float stacking_size = 0; // aligned size, independent of packing contributions
  bool first_in_track = false, last_in_track = false; // any spanned track, before self-alignment
};
struct GridLaneLayout {
  GridUsedTracks tracks;
  std::vector<GridLaneArea> areas; // input order, logical start coordinates
  float stacking_size = 0;
  float grid_size = 0;
  float stacking_start = 0; // aligned range, not the content box
  float stacking_extent = 0;
  bool columns = true;
  float track_gap = 0;
  GridLineNames placement_names; // inherited and area names omitted by CSSOM
  std::vector<float> shared_sizes; // inherited sizes before edge clamping
  bool fill_reverse = false, track_reverse = false; // independent alignment directions
};

// For wrapping content supply sizes measured at the resulting lane width.
[[nodiscard]] Result<GridLaneLayout> layout_grid_lanes(
    const GridTemplate& grid, std::span<const GridLaneItem> items, GridLaneOptions options);

} // namespace cgpui
