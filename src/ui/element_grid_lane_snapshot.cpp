#include "element_grid_lane_snapshot_internal.hpp"
#include "element_grid_lane_baselines_internal.hpp"
#include "element_grid_lane_overflow_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

Result<GridLaneLayout> finish_lanes(LaneParent parent, Axis& tracks, float size,
    std::span<const GridLaneItem> source, std::span<const LaneItem> items, GridLaneOptions options,
    std::span<const GridLaneSubgrid> children, std::vector<GridLayout>& layouts) {
  const auto& [spec, columns, grid, before] = parent;
  const auto& axis = columns ? spec.columns : spec.rows;
  GridLaneLayout result;
  result.grid_size = size;
  fit_lane_tracks(tracks, size, options);
  const auto gap = lane_gap(grid, options, size);
  if (!stack_lanes(result, tracks, items, options, gap) ||
      !position_lane_baselines(result, source, parent))
    return std::unexpected(Error{ErrorCode::invalid_argument, "no admissible grid-lanes position"});
  align_stacking(result, grid, source, options, gap);
  arrange_lane_children(children, result, spec, tracks, columns, before, layouts);
  result.track_gap = std::max(tracks.gap, tracks.distributed_gap);
  if (axis.inherited || !axis.explicit_name_counts.empty()) result.placement_names = axis.names;
  if (axis.inherited) result.shared_sizes = std::move(tracks.inherited_sizes);
  for (std::size_t i = 0; i < axis.explicit_name_counts.size(); ++i)
    tracks.names[before + i].resize(axis.explicit_name_counts[i]);
  for (std::size_t i = 0; i < axis.inherited_name_counts.size(); ++i) {
    auto& names = tracks.names[before + i];
    names.erase(names.begin(), names.begin() + axis.inherited_name_counts[i]);
  }
  result.tracks = {std::move(tracks.sizes), tracks.snapshot_offsets(), std::move(tracks.names),
                   before, axis.count(), axis.inherited};
  return result;
}

} // namespace cgpui::grid_detail
