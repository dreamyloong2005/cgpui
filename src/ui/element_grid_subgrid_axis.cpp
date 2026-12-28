#include "element_grid_subgrid_internal.hpp"
#include "element_grid_transfer_minimum_internal.hpp"

#include "element_grid_internal.hpp"

#include <algorithm>
#include <limits>

namespace cgpui::grid_detail {

SharedAxis shared_axis(const ParentTracks& parent, bool columns) {
  const auto& t = parent.owner->grid_template();
  const bool width = columns == (t.writing_mode == GridWritingMode::horizontal_tb);
  const bool parent_columns = width == parent.spec->horizontal;
  const auto& spec = parent_columns ? parent.spec->columns : parent.spec->rows;
  const bool reversed = t.axis_reversed(columns);
  return {parent_columns ? *parent.columns : *parent.rows, spec,
          parent_columns ? parent.column_range : parent.row_range,
          parent_columns ? parent.before_columns : parent.before_rows,
          reversed != spec.reversed};
}

std::pair<float, float> edge_insets(const Style& box, bool width, bool reversed) {
  const auto& p = box.padding;
  const auto& m = box.margin;
  const float low = width ? p.left + m.left : p.top + m.top;
  const float high = width ? p.right + m.right : p.bottom + m.bottom;
  return reversed ? std::pair{high, low} : std::pair{low, high};
}

void subgrid_box(Style& box, LayoutInput& input) {
  const auto& parent = *input.parent_tracks;
  const auto& t = parent.owner->grid_template();
  if (t.containment.independent() || (!t.subgrid_columns && !t.subgrid_rows)) return;
  const bool horizontal = t.writing_mode == GridWritingMode::horizontal_tb;
  auto& limits = input.constraints;
  if ((horizontal ? t.subgrid_columns : t.subgrid_rows) &&
      shared_axis(parent, horizontal).range.definite()) {
    const auto from = shared_axis(parent, horizontal);
    limits.min_size.width = limits.max_size.width = from.tracks.length(from.range);
    box.preferred_size.width = box.min_size.width = 0;
    box.max_size.width = std::numeric_limits<float>::infinity();
    box.percentage_size.width.reset();
  }
  if ((horizontal ? t.subgrid_rows : t.subgrid_columns) &&
      shared_axis(parent, !horizontal).range.definite()) {
    const auto from = shared_axis(parent, !horizontal);
    limits.min_size.height = limits.max_size.height = from.tracks.length(from.range);
    box.preferred_size.height = box.min_size.height = 0;
    box.max_size.height = std::numeric_limits<float>::infinity();
    box.percentage_size.height.reset();
  }
}

void inherit_axis(AxisSpec& axis, const ParentTracks& parent, bool columns,
                  const Style& box, bool custom_gap) {
  const auto& t = parent.owner->grid_template();
  const auto from = shared_axis(parent, columns);
  const auto& source = from.tracks;
  const auto range = from.range;
  const bool width = columns == (t.writing_mode == GridWritingMode::horizontal_tb);
  const auto [start, end] = edge_insets(box, width, axis.reversed);
  axis.inherited = true;
  axis.distribution = GridDistribution::start;
  // Read the actual distributed gap, never infer it from rounded positions.
  // During intrinsic probes the parent may not have positioned tracks yet.
  const float gap = std::max(source.gap, source.distributed_gap);
  if (!custom_gap) axis.gap = gap;
  const float delta = (gap - axis.gap) / 2;
  // §9 and §12.1: a descendant sizes the ancestor as a direct item.
  // Preserve fixed maxima separately from the signed used geometry;
  // an allocated pixel size doesn't make an intrinsic or fr track fixed.
  const float fixed_gap = fixed_track_gap(from.spec);
  axis.inherited_fixed_gap = custom_gap ? axis.gap : fixed_gap;
  const float fixed_delta = (fixed_gap - axis.inherited_fixed_gap) / 2;
  axis.inherited_maxima.reserve(range.span);
  if (!source.indefinite.empty()) axis.indefinite.push_back(0);
  for (int i = 0; i < range.span; ++i) {
    const int k = from.reverse ? range.end() - 1 - i : range.start + i;
    if (!source.indefinite.empty()) {
      const bool unknown = source.indefinite[k] != source.indefinite[k+1];
      axis.indefinite.push_back(axis.indefinite.back() + unknown);
    }
    const float inherited = source.inherited ? source.inherited_sizes[k] : source.sizes[k];
    const float size = inherited + (i == 0 ? -start : delta) +
                       (i + 1 == range.span ? -end : delta);
    axis.inherited_sizes.push_back(size);
    axis.tracks.push_back(GridTrack::px(positive(size)));
    auto maximum = fixed_track_maximum(source, from.spec, k);
    if (maximum) *maximum += (i == 0 ? -start : fixed_delta) +
                             (i + 1 == range.span ? -end : fixed_delta);
    axis.inherited_maxima.push_back(maximum);
  }
  axis.auto_fit.resize(range.span);
  inherit_names(axis, from, columns ? t.column_names : t.row_names,
                columns ? t.column_repeats : t.row_repeats);
}

void Axis::position_inherited() {
  // An edge inset can be wider than the first track. Clamp its own
  // available size, not the location of the next shared grid line.
  double cursor = 0;
  for (std::size_t i = 0; i < inherited_sizes.size(); ++i) {
    offsets[i] = cursor;
    sizes[i] = positive(inherited_sizes[i]);
    cursor += static_cast<double>(inherited_sizes[i]) + gap;
  }
}

} // namespace cgpui::grid_detail
