#include "cgpui/ui/grid_lane_inheritance.hpp"

#include "element_grid_lane_snapshot_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {
namespace grid_detail {

Result<GridLaneLayout> pack_shared_axis(LaneParent parent, std::span<const GridLaneItem> source,
                                        GridLaneOptions options) {
  const auto& axis = parent.columns ? parent.spec.columns : parent.spec.rows;
  std::vector<LaneItem> items;
  for (const auto& item : source) {
    if (!valid_lane_item(item))
      return std::unexpected(Error{ErrorCode::invalid_argument, "invalid nested lane contribution"});
    const auto& p = item.placement;
    const auto local = resolve(parent.columns ? p.column : p.row, axis, p.area);
    items.push_back({&item, local, items.size()});
  }
  std::stable_sort(items.begin(), items.end(), [](const auto& x, const auto& y) {
    return x.source->placement.order < y.source->placement.order;
  });
  Axis used(axis, Plan{.columns = axis.count()}, true);
  std::vector<GridLayout> ignored;
  return finish_lanes(parent, used, *axis.available, source, items, options, {}, ignored);
}

} // namespace grid_detail

Result<GridLaneLayout> layout_subgridded_grid_lanes(const GridTemplate& grid,
    const GridLayout& assigned, std::span<const GridLaneItem> source, GridLaneOptions options) {
  using namespace grid_detail;
  const bool cols = lane_orientation(grid, options);
  const auto& tracks = cols ? assigned.columns : assigned.rows;
  const auto n = tracks.sizes.size();
  const auto invalid = [] {
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid Grid subgrid assignment"});
  };
  if (!grid.shares_axis(cols) || assigned.writing_mode != grid.writing_mode ||
      !tracks.subgrid || !tracks.shared || n == 0 || n > axis_limit || tracks.explicit_start ||
      tracks.explicit_count != static_cast<int>(n) || tracks.offsets.size() != n || tracks.names.size() != n+1 ||
      tracks.shared->placement_names.size() != n+1 || tracks.shared->signed_sizes.size() != n)
    return invalid();
  Spec spec{.horizontal = grid.writing_mode == GridWritingMode::horizontal_tb};
  auto& axis = cols ? spec.columns : spec.rows;
  axis.gap = tracks.shared->gap;
  axis.available = cols == spec.horizontal ? assigned.content.size.width : assigned.content.size.height;
  for (float v : {*axis.available, axis.gap, options.stacking_extent.value_or(0), options.fit_tolerance})
    if (!std::isfinite(v) || v < 0) return invalid();
  axis.inherited = true;
  axis.distribution = GridDistribution::start;
  axis.reversed = grid.axis_reversed(cols);
  axis.names = tracks.shared->placement_names;
  axis.inherited_sizes = tracks.shared->signed_sizes;
  axis.auto_fit.resize(n);
  for (std::size_t i = 0; i < n; ++i) {
    if (!std::isfinite(tracks.offsets[i]) || !std::isfinite(axis.inherited_sizes[i]) ||
        positive(axis.inherited_sizes[i]) != tracks.sizes[i])
      return invalid();
    axis.tracks.push_back(GridTrack::px(tracks.sizes[i]));
  }
  auto layout = pack_shared_axis({spec, cols, grid}, source, options);
  if (layout) layout->tracks.names = tracks.names;
  return layout;
}

} // namespace cgpui
