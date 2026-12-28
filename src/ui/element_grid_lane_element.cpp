#include "element_grid_lane_baselines_internal.hpp"
#include "element_grid_overflow_policy_internal.hpp"
#include "element_grid_lane_tracks_internal.hpp"
#include "element_grid_lane_orthogonal_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include "element_grid_subgrid_internal.hpp"
#include "cgpui/ui/grid_lane_container_baseline.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include <cmath>
#include <limits>
namespace cgpui::grid_detail {

// Measure each child at its chosen breadth, including in intrinsic probes.
bool Layout::run_lane_element(bool intrinsic) {
  GridLaneOptions options;
  if (!element_lane_options(root_, input_.parent_tracks, options)) return false;
  options.host = overflow_axes(root_, &style_).scrollable() ? GridLayoutHost::scrollport : host_;
  const bool cols = options.columns;
  const bool width = cols == horizontal_;
  auto& axis = cols ? columns_ : rows_;
  if (intrinsic && width && axis.inherited) return false;
  options.stacking_extent = (cols ? spec_.rows : spec_.columns).available;
  std::vector<GridLaneItem> source(plan_.items.size());
  std::vector<LaneItem> items;
  const auto size = element_lane_tracks(*this, t_, input_, spec_, plan_, axis, options, source, items);
  if (!size) return false;
  const LaneInlineProbe inline_probe(t_, plan_, input_, options);
  GridLaneLayout result;
  result.grid_size = *size;
  const float gap = lane_gap(t_, options, result.grid_size);
  const auto unnamed = unnamed_lane_parent(spec_);
  // Preserve the item's stacking range for break and baseline ordering.
  const auto lane_parent = [&](std::size_t i, Range range) {
    auto parent = parent_for(plan_.items[i]);
    (cols ? parent.column_range : parent.row_range) = range;
    (cols ? parent.row_range : parent.column_range) = {};
    if (!items[i].range.definite()) parent.spec = &unnamed;
    return parent;
  };
  std::vector<int> selected(items.size());
  const auto measure = [&](std::size_t i, Range range, float breadth) {
    auto& item = plan_.items[i];
    auto& child = *item.element;
    selected[i] = range.start;
    auto parent = lane_parent(i, range);
    auto input = input_;
    input.parent_tracks = &parent;
    input.constraints = {};
    const float cross = options.stacking_extent.value_or(std::numeric_limits<float>::infinity());
    resolve_lane_edges(t_, child, cols, options.fill_reverse, breadth, options.stacking_extent.value_or(0));
    const bool shared = shared_lane_axis(parent.owner, width);
    const bool fill = shared || stretches(alignment(t_, child, cols), &child, width);
    input.constraints.max_size = width ? Size{breadth, cross} : Size{cross, breadth};
    if (fill) (width ? input.constraints.min_size.width : input.constraints.min_size.height) = breadth;
    fit_css_item(input, child, fill && width, fill && !width);
    if (shared) {
      auto& c = input.constraints;
      if (width) c.min_size.width = c.max_size.width = breadth;
      else c.min_size.height = c.max_size.height = breadth;
    }
    const auto size = item.measured = child.layout(input).size;
    auto& entry = source[i];
    entry.stacking_size = width ? size.height : size.width;
    if (stretches(GridAlign::normal, &child, !width)) {
      const auto* s = box_style(unwrap(&child));
      const float max = s ? (width ? s->max_size.height : s->max_size.width) : 0;
      entry.stacking_maximum = s && std::isfinite(max) ? max : std::numeric_limits<float>::max();
    }
  };
  if (!stack_lanes(result, axis, items, options, gap, measure)) return false;
  const auto content = width ? Size{result.grid_size, result.stacking_size}
                             : Size{inline_probe.extent(result.stacking_size, axis, items, options, gap), *size};
  box_ = resolve_stack_box(content, style_, input_.constraints);
  if (intrinsic) return true;
  options.stacking_extent = width ? box_.content.height : box_.content.width;
  align_stacking(result, t_, source, options, gap);
  if (needs_baselines(width)) {
    std::vector<Contribution> actual;
    if (!lane_baseline_items(*this, plan_, input_, result, width, lane_parent, selected, actual)) return false;
    align_baselines(actual, width);
    resolve_baselines();
  }
  root_.set_layout_bounds({.size=box_.outer});
  std::vector<GridLaneStackingBaselines> baselines;
  std::vector<float> synthetic;
  const bool rl = t_.axis_reversed(false);
  for (std::size_t i = 0; i < items.size(); ++i) {
    auto& item = plan_.items[i];
    auto& area = result.areas[i];
    area.baseline_shift = baseline_shift(item.element, width);
    (cols ? item.columns : item.rows) = {area.track, area.span};
    auto size = item.measured;
    (width ? size.height : size.width) = area.stacking_size;
    // Dense packing may select an equal-width span of different tracks.
    // Capture only the final inherited tracks and stretched stacking size.
    auto parent = lane_parent(i, {area.track, area.span});
    if (capture_ && parent.owner && (parent.owner->grid_template().shares_axis(true) ||
                                     parent.owner->grid_template().shares_axis(false)))
      parent.snapshot = &capture_->subgrids.emplace_back();
    auto cell = size;
    (width ? cell.width : cell.height) = area.grid_size;
    const float pad = area.baseline_shift ? apply_baseline_padding(*item.element, cell, parent) : 0;
    if (pad && !stretches(alignment(t_, *item.element, cols), item.element, width))
      (width ? size.width : size.height) += pad;
    if (pad || parent.snapshot || (parent.owner && selected[i] != area.track) ||
        size.width != item.measured.width || size.height != item.measured.height) {
      auto input = input_;
      input.parent_tracks = &parent;
      input.constraints = {size, size};
      size = item.element->layout(input).size;
    }
    auto rect = grid_lane_margin_box(t_, result, i, source[i].placement, size).value_or(Rect{});
    rect.origin.x += box_.content_offset.x;
    rect.origin.y += box_.content_offset.y;
    item.flow_block_origin = horizontal_ ? rect.origin.y : rect.origin.x;
    item.element->place_layout(rect);
    if (!cols) continue;
    auto natural = [&](bool last) {
      auto at = item_baseline(item.element, size, last, !width);
      if (at && rl) *at = size.width - *at;
      return at;
    };
    baselines.push_back({natural(false), natural(true)});
    const float at = synthesize_baseline(item.element, size, !width);
    synthetic.push_back(rl ? size.width - at : at);
  }
  if (cols) {
    const auto group = grid_lane_stacking_baselines(result, baselines, synthetic).value_or(GridLaneStackingBaselines{});
    for (bool last : {false, true}) {
      auto at = last ? group.last : group.first;
      if (at) *at = width ? box_.content_offset.y + *at
                          : box_.content_offset.x + (rl ? box_.content.width - *at : *at);
      root_.block_baselines_[last] = at;
    }
  } else for (bool last : {false, true}) root_.block_baselines_[last] = container_baseline(last);
  const int before = cols ? plan_.before_columns : plan_.before_rows;
  const auto& spec = cols ? spec_.columns : spec_.rows;
  result.tracks = {axis.sizes, axis.snapshot_offsets(), axis.names, before, spec.count(), axis.inherited};
  result.shared_sizes = axis.inherited_sizes;
  result.placement_names = spec.names;
  if (capture_) lane_reach_ = grid_lane_scroll_size(t_, result, {}, {});
  position_out_of_flow(&result);
  auto& stacking = cols ? rows_ : columns_;
  stacking.stacking = true;
  stacking.gap = gap;
  return true;
}

} // namespace cgpui::grid_detail
