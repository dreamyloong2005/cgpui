#include "element_grid_lane_orthogonal_internal.hpp"
#include "element_grid_layout_internal.hpp"

namespace cgpui::grid_detail {

LaneInlineProbe::LaneInlineProbe(const GridTemplate& grid, const Plan& plan,
                                 LayoutInput input, const GridLaneOptions& options) {
  if (options.columns || options.stacking_extent || grid.writing_mode != GridWritingMode::horizontal_tb)
    return;
  // Grid 3 §5 / CSS Writing Modes §7.3: measure the stacking range
  // under the inline constraint, before the row area is assigned.
  // A definite item height (or max-height) can already force wrapping;
  // the row's used height must not feed back into the intrinsic width.
  input.parent_tracks = nullptr;
  for (std::size_t i = 0; i < plan.items.size(); ++i) {
    const auto& child = *plan.items[i].element;
    if (child.grid_placement().writing_mode.value_or(grid.writing_mode) == GridWritingMode::horizontal_tb ||
        !vertical_minimum(child, input.scale)) continue;
    if (widths_.empty()) widths_.resize(plan.items.size());
    input.constraints = {};
    constrain_css_item(input.constraints, child);
    widths_[i] = child.layout(input).size.width;
  }
}

float LaneInlineProbe::extent(float packed, const Axis& axis, std::span<const LaneItem> items,
                              GridLaneOptions options, float gap) const {
  if (widths_.empty()) return packed;
  bool changed = false;
  std::vector<GridLaneItem> sizes(items.size());
  std::vector<LaneItem> probe(items.begin(), items.end());
  for (auto& item : probe) {
    const float used = item.source->stacking_size;
    auto& size = sizes[item.index];
    size.stacking_size = widths_[item.index].value_or(used);
    changed |= size.stacking_size != used;
    item.source = &size;
  }
  // Changing an earlier contribution can change a later item's lane,
  // not just its offset. Replay packing without relaying out any child.
  GridLaneLayout intrinsic;
  return changed && stack_lanes(intrinsic, axis, probe, options, gap) ? intrinsic.stacking_size : packed;
}

} // namespace cgpui::grid_detail
