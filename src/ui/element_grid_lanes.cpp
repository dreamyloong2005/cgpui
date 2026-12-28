#include "element_grid_lane_snapshot_internal.hpp"
#include "element_grid_lane_tracks_internal.hpp"
#include "element_grid_lane_distribution_internal.hpp"
#include "element_grid_layout_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {

Result<GridLaneLayout> layout_grid_lanes(const GridTemplate& grid,
    std::span<const GridLaneItem> source, GridLaneOptions options) {
  std::vector<GridLayout> ignored;
  return grid_detail::arrange_lanes(grid, source, options, {}, ignored);
}

Result<GridLaneLayout> grid_detail::arrange_lanes(const GridTemplate& grid,
    std::span<const GridLaneItem> source, GridLaneOptions options,
    std::span<const GridLaneSubgrid> children, std::vector<GridLayout>& layouts) {
  const bool cols = lane_orientation(grid, options);
  if (grid.shares_axis(cols))
    return std::unexpected(Error{ErrorCode::invalid_argument, "expected an independent grid-lanes axis"});
  auto measured = measure_lane_tracks(grid, source, options, children);
  if (!measured) return std::unexpected(std::move(measured.error()));
  auto& [spec, tracks, before, size, items] = *measured;
  return finish_lanes({spec, cols, grid, before}, tracks, size, source, items, options, children, layouts);
}

Result<grid_detail::LaneTracks> grid_detail::measure_lane_tracks(const GridTemplate& grid,
    std::span<const GridLaneItem> source, GridLaneOptions options, std::span<const GridLaneSubgrid> children) {
  const bool cols = options.columns;
  auto invalid = [](const char* reason) {
    return std::unexpected(Error{ErrorCode::invalid_argument, reason});
  };
  for (float size : {options.available, options.fit_tolerance, options.minimum.value_or(0),
                     options.maximum.value_or(0), options.stacking_extent.value_or(0)})
    if (!std::isfinite(size) || size < 0) return invalid("invalid grid-lanes dimension");
  // With no inherited axis, subgrid computes to a used track list of none.
  const bool none = cols ? grid.subgrid_columns : grid.subgrid_rows;
  const auto clamp = [&](float size) {
    return std::max(options.minimum.value_or(0), std::min(options.maximum.value_or(size), size));
  };
  std::span<const GridRepeat> groups = cols ? grid.column_repeats : grid.row_repeats;
  Spec spec{};
  spec.horizontal = grid.writing_mode == GridWritingMode::horizontal_tb;
  auto& axis = cols ? spec.columns : spec.rows;
  (cols ? spec.rows : spec.columns).available = options.stacking_extent;
  axis.reversed = grid.axis_reversed(cols);
  if (!options.intrinsic) axis.available = clamp(options.available);
  axis.repeat_min = options.minimum;
  if (options.maximum) axis.repeat_max = clamp(*options.maximum);
  axis.automatic_minimum = true;
  axis.implicit = cols ? grid.auto_columns : grid.auto_rows;
  axis.distribution = track_distribution(logical_distribution(grid, cols), options.track_reverse);
  axis.gap_offset = (cols ? grid.column_gap : grid.row_gap).value_or(0);
  axis.gap_percent = (cols ? grid.column_gap_percent : grid.row_gap_percent).value_or(0);
  axis.gap_calculation = cols ? grid.column_gap_calculation : grid.row_gap_calculation;
  axis.gap = breadth(GridTrack::Kind::percentage, axis.gap_percent, axis.available.value_or(0),
                     axis.gap_offset, axis.gap_calculation);
  std::vector<LaneItem> items;
  for (const auto& item : source) {
    if (!valid_lane_item(item)) return invalid("invalid lane item contribution");
    const auto& p = cols ? item.placement.column : item.placement.row;
    items.push_back({&item, {unplaced, std::clamp(p.span, 1, track_limit)}, items.size()});
  }
  std::span<const GridTrack> list = cols ? grid.columns : grid.rows;
  if (none) { list = {}; groups = {}; }
  for (const auto& child : children) items[child.item_index].child = &child;
  LaneParent parent{spec, cols, grid};
  auto sizes = hypothetical_sizes(parent, list, groups, items);
  if (!sizes) return invalid("invalid or excessive grid-lanes auto-repeat");
  axis.hypothetical_repeat = std::move(*sizes);
  repeat_tracks(axis, list, groups);
  const auto& names = cols ? grid.column_names : grid.row_names;
  for (std::size_t i = 0; !none && i < std::min(names.size(), axis.names.size()); ++i)
    axis.names[i].insert(axis.names[i].begin(), names[i].begin(), names[i].end());
  add_areas(spec, grid.areas);
  for (auto& item : items) {
    const auto& p = item.source->placement;
    item.range = resolve(cols ? p.column : p.row, axis, p.area);
  }
  std::stable_sort(items.begin(), items.end(), [](const auto& a, const auto& b) {
    return a.source->placement.order < b.source->placement.order;
  });
  const auto plan = lane_occupancy(items, axis.count(), options.track_reverse);
  Axis tracks(axis, plan, true);
  parent.before = plan.before_columns;
  if (!size_lanes(tracks, items, parent))
    return invalid("excessive grid-lanes sizing expansion");
  const bool minimum = cols && grid.inline_sizing == GridSizing::min_content;
  const float size = axis.available ? *axis.available : clamp(minimum ? tracks.min_extent() : tracks.extent());
  if (!std::isfinite(size)) return invalid("nonfinite lane size");
  // §7.2.3.2: freeze intrinsic preferred sizes and rebuild auto-repeats once.
  const bool freeze = cols ? grid.inline_sizing != GridSizing::automatic
                           : grid.block_sizing == GridSizing::fit_content;
  if (!axis.available && freeze && axis.auto_repeat) {
    options.available = size;
    options.intrinsic = false;
    return measure_lane_tracks(grid, source, options, children);
  }
  return LaneTracks{std::move(spec), std::move(tracks), parent.before, size, std::move(items)};
}

} // namespace cgpui
