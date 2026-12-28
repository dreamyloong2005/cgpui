#include "cgpui/ui/grid_lane_inheritance.hpp"

#include "element_grid_lane_snapshot_internal.hpp"
#include "element_grid_subgrid_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {
namespace {
using namespace grid_detail;

bool valid_snapshot(const GridLaneLayout& parent, const GridLaneArea& area) {
  const auto& t = parent.tracks;
  const auto n = t.sizes.size();
  if (n > axis_limit || t.offsets.size() != n || t.names.size() != n + 1 ||
      t.explicit_start < 0 || t.explicit_count < 0 ||
      static_cast<std::size_t>(t.explicit_start) + t.explicit_count > n ||
      area.track < 0 || area.span < 1 || static_cast<std::size_t>(area.track) + area.span > n ||
      (!parent.shared_sizes.empty() && parent.shared_sizes.size() != n)) return false;
  return std::isfinite(area.grid_size) && area.grid_size >= 0 &&
         std::isfinite(parent.track_gap) && parent.track_gap >= 0;
}

// Restore the explicit origin. Auto placement deliberately suppresses
// parent names, but not the assigned span, sizes or gap (§3.2).
void restore(AxisSpec& axis, const GridLaneLayout& parent, bool automatic) {
  const auto& used = parent.tracks;
  if (automatic) {
    axis.names.emplace_back();
    return;
  }
  axis.tracks.resize(used.explicit_count);
  const auto begin = used.names.begin() + used.explicit_start;
  axis.names.assign(begin, begin + used.explicit_count + 1);
  if (parent.placement_names.size() == axis.names.size()) axis.names = parent.placement_names;
}

} // namespace

Result<GridLayout> layout_grid_lane_subgrid_child(
    const GridTemplate& parent_grid, const GridLaneLayout& parent, GridLaneSubgrid child) {
  const auto i = child.item_index;
  const auto& grid = child.element.grid_template();
  const bool horizontal = parent_grid.writing_mode == GridWritingMode::horizontal_tb;
  const bool local = (parent.columns == horizontal) == (grid.writing_mode == GridWritingMode::horizontal_tb);
  if (i >= parent.areas.size() || !valid_snapshot(parent, parent.areas[i]) ||
      !grid.shares_axis(local))
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid shared lane assignment"});
  Spec spec{.horizontal=horizontal};
  auto& prior = parent.columns ? spec.columns : spec.rows;
  prior.reversed = parent_grid.axis_reversed(parent.columns);
  restore(prior, parent, parent.areas[i].automatic);
  Axis tracks(AxisSpec{}, Plan{}, true);
  tracks.sizes = parent.tracks.sizes;
  tracks.offsets.assign(parent.tracks.offsets.begin(), parent.tracks.offsets.end());
  tracks.gap = parent.track_gap;
  tracks.inherited = !parent.shared_sizes.empty();
  tracks.inherited_sizes = parent.shared_sizes;
  std::vector<GridLayout> out;
  arrange_lane_children({&child, 1}, parent, spec, tracks, parent.columns, parent.tracks.explicit_start, out);
  return std::move(out.front());
}

Result<GridLaneLayout> layout_inherited_grid_lanes(
    const GridTemplate& parent_grid, const GridLaneLayout& parent, std::size_t item_index,
    const GridTemplate& grid, std::span<const GridLaneItem> source, EdgeSizes insets,
    GridLaneOptions options) {
  const auto invalid = [](const char* reason) {
    return std::unexpected(Error{ErrorCode::invalid_argument, reason});
  };
  if (item_index >= parent.areas.size() || !valid_snapshot(parent, parent.areas[item_index]))
    return invalid("missing parent lane area or invalid track snapshot");
  for (float v : {insets.left, insets.right, insets.top, insets.bottom,
                  options.stacking_extent.value_or(0), options.fit_tolerance})
    if (!std::isfinite(v) || v < 0) return invalid("invalid nested lane dimension");
  const auto& a = parent.areas[item_index];
  const bool cols = lane_orientation(grid, options);
  const bool width = cols == (grid.writing_mode == GridWritingMode::horizontal_tb);
  Spec ancestor{};
  ancestor.horizontal = parent_grid.writing_mode == GridWritingMode::horizontal_tb;
  if (!grid.shares_axis(cols) ||
      width != (parent.columns == ancestor.horizontal))
    return invalid("nested lanes must share the parent grid axis");
  auto& prior = parent.columns ? ancestor.columns : ancestor.rows;
  prior.reversed = parent_grid.axis_reversed(parent.columns);
  restore(prior, parent, a.automatic);
  Axis tracks(AxisSpec{}, Plan{}, true);
  tracks.sizes = parent.tracks.sizes;
  tracks.gap = parent.track_gap;
  tracks.inherited = !parent.shared_sizes.empty();
  tracks.inherited_sizes = parent.shared_sizes;
  const Range range{a.track, a.span};
  const int before = parent.tracks.explicit_start;
  const GridElement child(grid);
  const ParentTracks from{&child, &tracks, &tracks, parent.columns ? range : Range{},
      parent.columns ? Range{} : range, &ancestor, before, before, nullptr};
  Spec spec{};
  spec.horizontal = grid.writing_mode == GridWritingMode::horizontal_tb;
  auto& axis = cols ? spec.columns : spec.rows;
  axis.reversed = grid.axis_reversed(cols);
  const float size = positive(a.grid_size - (width ? insets.left + insets.right
                                                  : insets.top + insets.bottom));
  const auto gap = cols ? grid.column_gap : grid.row_gap;
  const auto percent = cols ? grid.column_gap_percent : grid.row_gap_percent;
  axis.available = size;
  const auto& calc = cols ? grid.column_gap_calculation : grid.row_gap_calculation;
  axis.gap = breadth(GridTrack::Kind::percentage, percent.value_or(0), size, gap.value_or(0), calc);
  inherit_axis(axis, from, cols, Style{.padding = insets}, gap || percent || calc);
  add_areas(spec, grid.areas);
  return pack_shared_axis({spec, cols, grid}, source, options);
}

} // namespace cgpui
