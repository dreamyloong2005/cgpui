#include "element_grid_layout_internal.hpp"
#include "element_grid_subgrid_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {
GridTemplate GridTemplate::css() {
  GridTemplate t;
  t.justify_items = t.align_items = GridAlign::normal;
  t.justify_content = t.align_content = GridDistribution::normal;
  t.automatic_minimum = true;
  t.baseline_fallback = GridBaselineFallback::grid_order;
  return t;
}
} // namespace cgpui

namespace cgpui::grid_detail {
namespace {

// CSS Align §4.2: distribute contents before aligning the box itself.
// Match physical axes, but use the item's original first/last preference.
GridDistribution distribution(const GridTemplate& t, bool columns, const ParentTracks* parent) {
  using D = GridDistribution;
  const auto authored = columns ? t.justify_content : t.align_content;
  if (parent && parent->owner && parent->spec &&
      (authored == D::normal || authored == D::baseline || authored == D::last_baseline)) {
    const bool width = columns == (t.writing_mode == GridWritingMode::horizontal_tb);
    const auto align = distribution_baseline(parent, *parent->owner, width);
    if (align == GridAlign::baseline) return D::start;
    if (align == GridAlign::last_baseline) return D::safe_end;
  }
  return logical_distribution(t, columns);
}

void populate(AxisSpec& axis, const GridTemplate& t, const Style& style,
              const ParentTracks* parent, bool columns) {
  const auto& list = columns ? t.columns : t.rows;
  const auto& names = columns ? t.column_names : t.row_names;
  axis.implicit = columns ? t.auto_columns : t.auto_rows;
  axis.automatic_minimum = t.automatic_minimum;
  axis.reversed = t.axis_reversed(columns);
  const bool width = columns == (t.writing_mode == GridWritingMode::horizontal_tb);
  const auto [start, end] = edge_insets(style, width, axis.reversed);
  const float min_size = width ? style.min_size.width : style.min_size.height;
  const float max_size = width ? style.max_size.width : style.max_size.height;
  if (min_size > 0) axis.repeat_min = positive(min_size - start - end);
  if (std::isfinite(max_size))
    axis.repeat_max = positive(std::max(min_size, max_size) - start - end);
  const auto gap = columns ? t.column_gap : t.row_gap;
  const auto percent = columns ? t.column_gap_percent : t.row_gap_percent;
  axis.gap_percent = percent.value_or(0);
  axis.gap_offset = percent ? gap.value_or(0) : 0;
  axis.gap_calculation = columns ? t.column_gap_calculation : t.row_gap_calculation;
  const bool dependent = percent || axis.gap_calculation;
  axis.gap = dependent ? breadth(GridTrack::Kind::percentage, axis.gap_percent, axis.available.value_or(0),
                                 axis.gap_offset, axis.gap_calculation) : positive(gap.value_or(style.gap));
  axis.distribution = distribution(t, columns, parent);
  if (columns ? t.subgrid_columns : t.subgrid_rows) {
    if (parent && t.shares_axis(columns) && shared_axis(*parent, columns).range.definite())
      inherit_axis(axis, *parent, columns, style, gap || dependent || style.gap > 0);
    else axis.names.emplace_back(); // No parent grid: used value is none (§7.2).
    return;
  }
  repeat_tracks(axis, list, columns ? t.column_repeats : t.row_repeats);
  for (std::size_t i = 0; i < std::min(names.size(), axis.names.size()); ++i) {
    axis.names[i].insert(axis.names[i].begin(), names[i].begin(), names[i].end());
  }
}

} // namespace

Spec expand(const GridTemplate& t, const Style& style, LayoutConstraints limits,
            const ParentTracks* parent) {
  Spec spec{.flow = t.flow, .justify_items = t.justify_items, .align_items = t.align_items};
  const auto box = resolve_stack_box({}, style, limits);
  const bool horizontal = spec.horizontal = t.writing_mode == GridWritingMode::horizontal_tb;
  if (style.preferred_size.width > 0 || limits.min_size.width == limits.max_size.width) {
    (horizontal ? spec.columns : spec.rows).available = box.content.width;
  }
  if (style.preferred_size.height > 0 || limits.min_size.height == limits.max_size.height) {
    (horizontal ? spec.rows : spec.columns).available = box.content.height;
  }
  populate(spec.columns, t, style, parent, true);
  populate(spec.rows, t, style, parent, false);
  // An orthogonal row subgrid sharing a column lane has no parent row
  // (and therefore no grid area breadth) to size its standalone columns.
  if (parent && spec.rows.inherited && !spec.columns.available && t.automatic_minimum &&
      t.inline_sizing == GridSizing::automatic &&
      (!t.lanes || t.lanes->display == GridLaneDisplay::unspecified)) {
    spec.standalone_lane_columns = parent->column_range.definite() && !parent->row_range.definite();
    if (!parent->column_range.definite())
      spec.stacking_inline_space = parent->spec->columns.available;
  }
  if (parent) spec.item_inline_space = parent->item_inline_space;
  add_areas(spec, t.areas);
  if (parent) inherit_areas(spec, *parent);
  return spec;
}

} // namespace cgpui::grid_detail
