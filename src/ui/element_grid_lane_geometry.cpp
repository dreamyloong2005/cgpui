#include "cgpui/ui/grid_lane_geometry.hpp"

#include "element_grid_layout_internal.hpp"
#include "element_grid_position_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {
namespace {
using namespace grid_detail;

struct Directions {
  bool width, rx, ry;
  float w, h;

  Directions(const GridTemplate& grid, const GridLaneLayout& l) {
    const bool horizontal = grid.writing_mode == GridWritingMode::horizontal_tb;
    width = horizontal == l.columns;
    rx = grid.axis_reversed(horizontal);
    ry = grid.axis_reversed(!horizontal);
    w = width ? l.grid_size : l.stacking_extent;
    h = width ? l.stacking_extent : l.grid_size;
  }

  Rect physical(Edges tracks, Edges stack) const {
    const auto x = width ? tracks : stack;
    const auto y = width ? stack : tracks;
    return {{rx ? w - x.end : x.start, ry ? h - y.end : y.start},
            {positive(x.end - x.start), positive(y.end - y.start)}};
  }
};
} // namespace

Result<Rect> grid_lane_margin_box(const GridTemplate& grid, const GridLaneLayout& layout,
    std::size_t index, const GridPlacement& p, Size outer) {
  if (index >= layout.areas.size() || !std::isfinite(outer.width) || !std::isfinite(outer.height) ||
      outer.width < 0 || outer.height < 0)
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid grid-lanes margin box"});
  const auto& area = layout.areas[index];
  const Directions d(grid, layout);
  const auto size = d.width ? outer.width : outer.height;
  auto align = layout.columns ? p.justify_self : p.align_self;
  if (align == GridAlign::automatic) align = layout.columns ? grid.justify_items : grid.align_items;
  if ((align == GridAlign::baseline || align == GridAlign::last_baseline) &&
      reversed_baseline(grid, p, layout.columns))
    align = align == GridAlign::baseline ? GridAlign::last_baseline : GridAlign::baseline;
  const float free = area.grid_size - size;
  const auto& m = p.auto_margins;
  const bool before = d.width ? m.left : m.top, after = d.width ? m.right : m.bottom;
  const auto resolved = logical_alignment(align, grid, p, layout.columns, layout.track_reverse);
  float shift = offset(resolved, free, area.baseline_shift);
  if (free > 0 && (before || after)) {
    const bool reverse = d.width ? d.rx : d.ry;
    shift = before && after ? free / 2 : (reverse ? after : before) ? free : 0;
  }
  const float start = area.grid_offset + shift;
  const float x = d.width ? start : area.stacking_offset;
  const float y = d.width ? area.stacking_offset : start;
  // Reflect the origin before subtracting the measured size, as Grid
  // does for its cells. Forming the far edge first loses precision for
  // fractional distributed gaps and can erase a small size entirely.
  Rect box{{d.rx ? d.w - x - outer.width : x, d.ry ? d.h - y - outer.height : y}, outer};
  // Grid 3 §4.4.1: relative offsets don't change placement or track
  // sizing. Only the grid axis gets its basis from the assigned area.
  const Size basis = d.width ? Size{area.grid_size, layout.stacking_extent}
                             : Size{layout.stacking_extent, area.grid_size};
  EdgeSizes offsets{};
  resolve_edges(offsets, p.inset, basis, true);
  box.origin.x += p.inset.right && (!p.inset.left || d.rx) ? -offsets.right : offsets.left;
  box.origin.y += p.inset.bottom && (!p.inset.top || d.ry) ? -offsets.bottom : offsets.top;
  return box;
}

Result<Rect> grid_lane_containing_block(const GridTemplate& grid,
    const GridLaneLayout& layout, const GridPlacement& p, EdgeSizes pad) {
  const Directions d(grid, layout);
  const auto& tracks = layout.tracks;
  const auto& sizes = layout.shared_sizes.empty() ? tracks.sizes : layout.shared_sizes;
  const int first = tracks.explicit_start;
  const int count = tracks.explicit_count;
  if (tracks.sizes.size() != tracks.offsets.size() || tracks.names.size() != tracks.sizes.size() + 1 ||
      first < 0 || count < 0 || count > axis_limit || sizes.size() != tracks.sizes.size() ||
      !std::ranges::all_of(sizes, [](float v) { return std::isfinite(v); }) ||
      static_cast<std::size_t>(first) + count > tracks.sizes.size())
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid grid-lanes track snapshot"});
  const Edges x = d.rx ? Edges{-pad.right, d.w + pad.left} : Edges{-pad.left, d.w + pad.right};
  const Edges y = d.ry ? Edges{-pad.bottom, d.h + pad.top} : Edges{-pad.top, d.h + pad.bottom};
  Spec spec{};
  auto& axis = layout.columns ? spec.columns : spec.rows;
  axis.tracks.resize(count);
  axis.names.assign(tracks.names.begin() + first, tracks.names.begin() + first + count + 1);
  if (layout.placement_names.size() == axis.names.size()) axis.names = layout.placement_names;
  else add_areas(spec, grid.areas);
  const std::vector<double> offsets(tracks.offsets.begin(), tracks.offsets.end());
  const auto along = positioned_edges(layout.columns ? p.column : p.row, p.area, axis,
                                     offsets, sizes, first, d.width ? x : y);
  // Grid 3 §8: only lines 1/-2 and 2/-1 are available in this axis,
  // regardless of a track list specified in the stacking direction.
  AxisSpec range;
  range.tracks.resize(1);
  range.names.resize(2);
  const double start[]{layout.stacking_start};
  const float extent[]{layout.stacking_size};
  const auto cross = positioned_edges(layout.columns ? p.row : p.column, p.area, range,
                                      start, extent, 0, d.width ? y : x);
  return d.physical(along, cross);
}

} // namespace cgpui
