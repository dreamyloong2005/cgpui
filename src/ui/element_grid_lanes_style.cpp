#include "element_grid_lanes_internal.hpp"

#include <limits>

namespace cgpui::grid_detail {

bool lane_orientation(const GridTemplate& grid, GridLaneOptions& options) {
  if (!grid.lanes) return options.columns;
  const auto& style = *grid.lanes;
  const bool rows = !grid.rows.empty() || !grid.row_repeats.empty() || grid.subgrid_rows;
  const bool cols = !grid.columns.empty() || !grid.column_repeats.empty() || grid.subgrid_columns;
  options.columns = style.direction == GridLaneDirection::normal ? !rows || cols
                    : style.direction == GridLaneDirection::column;
  options.dense = style.dense;
  options.fill_reverse = style.fill_reverse;
  options.track_reverse = style.track_reverse;
  return options.columns;
}

bool element_lane_options(const GridElement& element, const ParentTracks* parent, GridLaneOptions& options) {
  const auto& t = element.grid_template();
  if (t.lanes && t.lanes->display != GridLaneDisplay::unspecified) {
    lane_orientation(t, options);
    return true;
  }
  // Grid 3 §3.2: subgridding a live parent's stacking axis makes that
  // axis a stacking axis too. A Grid parent assigns two definite ranges;
  // a lanes parent assigns just its grid axis. Match physical axes before
  // interpreting subgrid on an orthogonal child.
  if (!parent || parent->owner != &element || !parent->parent_layout ||
      parent->column_range.definite() == parent->row_range.definite()) return false;
  const bool width = parent->column_range.definite() == parent->spec->horizontal;
  options.columns = width == (t.writing_mode == GridWritingMode::horizontal_tb);
  return t.shares_axis(!options.columns);
}

// Percent tolerance resolves in the grid axis; the stacking gap uses
// the other axis, which may be indefinite until after placement.
float lane_gap(const GridTemplate& grid, GridLaneOptions& options, float size) {
  if (grid.lanes) {
    const auto& style = *grid.lanes;
    const auto t = style.tolerance;
    if (style.infinite) options.fit_tolerance = std::numeric_limits<float>::max();
    else if (t.kind == GridTrack::Kind::automatic) options.fit_tolerance = style.em;
    else options.fit_tolerance = breadth(t.kind, t.value, size, t.offset, t.calculation);
  }
  const bool cols = options.columns;
  const auto pct = cols ? grid.row_gap_percent : grid.column_gap_percent;
  const auto px = cols ? grid.row_gap : grid.column_gap;
  return breadth(GridTrack::Kind::percentage, pct.value_or(0), options.stacking_extent.value_or(0),
                 px.value_or(0), cols ? grid.row_gap_calculation : grid.column_gap_calculation);
}

} // namespace cgpui::grid_detail
