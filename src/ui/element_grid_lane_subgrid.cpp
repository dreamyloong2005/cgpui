#include "element_grid_lanes_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include "element_grid_subgrid_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui {

Result<GridLaneSubgridLayout> layout_grid_lane_subgrids(
    const GridTemplate& grid, std::span<const GridLaneItem> items, GridLaneOptions options,
    std::span<const GridLaneSubgrid> children) {
  std::vector<bool> requested(items.size());
  std::vector<GridLaneItem> source(items.begin(), items.end());
  const bool columns = grid_detail::lane_orientation(grid, options);
  const bool width = columns == (grid.writing_mode == GridWritingMode::horizontal_tb);
  for (const auto& child : children) {
    if (child.item_index >= items.size() || requested[child.item_index])
      return std::unexpected(Error{ErrorCode::invalid_argument, "invalid grid-lanes child index"});
    requested[child.item_index] = true;
    auto& p = source[child.item_index].placement;
    auto& axis = columns ? p.column : p.row;
    const auto& t = child.element.grid_template();
    const bool local = width == (t.writing_mode == GridWritingMode::horizontal_tb);
    if (t.shares_axis(local) &&
        !axis.explicit_span && axis.span == 1 && axis.span_name.empty())
      axis.span = local ? grid_detail::line_span(t.column_names, t.column_repeats)
                        : grid_detail::line_span(t.row_names, t.row_repeats);
  }
  GridLaneSubgridLayout result;
  auto parent = grid_detail::arrange_lanes(grid, source, options, children, result.children);
  if (!parent) return std::unexpected(parent.error());
  result.lanes = std::move(*parent);
  return result;
}

namespace grid_detail {

// §3.2: automatic placement cannot depend on inherited line names.
// The stacking-axis containing block and axis directions still apply.
Spec unnamed_lane_parent(const Spec& spec) {
  Spec plain{.horizontal = spec.horizontal};
  plain.columns.available = spec.columns.available;
  plain.rows.available = spec.rows.available;
  plain.columns.reversed = spec.columns.reversed;
  plain.rows.reversed = spec.rows.reversed;
  plain.columns.names.emplace_back();
  plain.rows.names.emplace_back();
  return plain;
}

namespace {
ParentTracks shared(const GridLaneSubgrid& child, const Axis& axis, const Axis& empty,
                    const Spec& spec, bool columns, int before, Range range) {
  return {&child.element, columns ? &axis : &empty, columns ? &empty : &axis,
          columns ? range : Range{}, columns ? Range{} : range, &spec,
          columns ? before : 0, columns ? 0 : before, nullptr};
}
} // namespace

bool lane_descendants(ProjectionBudget& budget, const GridLaneSubgrid& child, const Axis& axis, LaneParent parent,
                      Range range, std::vector<Contribution>& measures) {
  const Axis empty(AxisSpec{}, Plan{}, true);
  const auto plain = unnamed_lane_parent(parent.spec);
  const bool automatic = !range.definite();
  if (automatic) range.start = 0;
  auto from = shared(child, axis, empty,
      automatic ? plain : parent.spec, parent.columns, parent.before, range);
  from.projection = &budget;
  auto input = child.input;
  input.parent_tracks = &from;
  return Layout::subgrid_contributions(parent.columns == parent.spec.horizontal, input, measures);
}

void arrange_lane_children(std::span<const GridLaneSubgrid> children, const GridLaneLayout& layout,
    const Spec& spec, const Axis& tracks, bool columns, int before, std::vector<GridLayout>& out) {
  if (children.empty()) return;
  // An indefinite range marks the stacking axis as unavailable, including
  // for orthogonal writing modes. Never manufacture a single shared row.
  const Axis empty(AxisSpec{}, Plan{}, true);
  const auto plain = unnamed_lane_parent(spec);
  out.reserve(children.size());
  for (const auto& child : children) {
    const auto& area = layout.areas[child.item_index];
    const Range range{area.track, area.span};
    const auto parent = shared(child, tracks, empty,
        area.automatic ? plain : spec, columns, before, range);
    auto input = child.input;
    auto& limits = input.constraints;
    const bool width = columns == spec.horizontal;
    auto& maximum = width ? limits.max_size.width : limits.max_size.height;
    const auto minimum = width ? limits.min_size.width : limits.min_size.height;
    maximum = std::max(minimum, std::min(area.grid_size, maximum));
    input.parent_tracks = &parent;
    out.push_back(child.element.layout_grid(input));
  }
}

} // namespace grid_detail
} // namespace cgpui
