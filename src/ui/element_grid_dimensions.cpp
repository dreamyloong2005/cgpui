#include "element_grid_ratio_internal.hpp"
#include "element_grid_ratio_fit_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui::grid_detail {

// Do not place descendants during an intrinsic query. Only size the
// opposite axis if a width contribution needs its fitted area.
float Layout::intrinsic_width(float& minimum) {
  const auto text = root_.child_text_style();
  for (const auto& child : root_.children()) if (child) child->inherit_text_style(text);
  // Row lanes derive their intrinsic width from stacking, not Grid columns.
  if (run_lane_element(true)) return minimum = box_.outer.width;
  if (!horizontal_ && spec_.item_inline_space && root_.grid_placement().aspect_ratio) resolve_intrinsic_repeats();
  const auto& limits = input_.constraints;
  if (style_.preferred_size.width <= 0 && limits.min_size.width < limits.max_size.width)
    size_tracks(true);
  const auto& x = horizontal_ ? columns_ : rows_;
  const float width = intrinsic_extent(x);
  const float max = resolve_stack_box({width, 0}, style_, input_.constraints).outer.width;
  minimum = horizontal_ && t_.inline_sizing == GridSizing::max_content ? max :
      resolve_stack_box({x.min_extent(), 0}, style_, input_.constraints).outer.width;
  return max;
}

float Layout::intrinsic_extent(const Axis& axis) {
  const bool columns = &axis == &columns_;
  // Grid 3 §4.4.1: the stacking content box supplies *available*
  // space, not a hard max-width. A fit-content item can overflow it.
  const bool stack = columns && spec_.stacking_inline_space.has_value();
  const bool fitted = columns && spec_.item_inline_space.has_value();
  const auto mode = stack || fitted ? GridSizing::fit_content : columns ? t_.inline_sizing : t_.block_sizing;
  // Resolve the orthogonal inline axis before projecting wrapped lines
  // onto shared rows. With no stacking space to distribute, take each
  // base size (auto uses minimum contributions, not min-content).
  if (columns && spec_.standalone_lane_columns) {
    // A ratio transferred from a resolved shared row is already a
    // preferred inline size, even when its automatic minimum is zero.
    if (std::ranges::any_of(plan_.items, [](const Item& item) {
          return depends_on_ratio(*item.element);
        })) return axis.extent();
    return axis.min_extent(SizingMode::layout);
  }
  if (axis.definite || mode == GridSizing::automatic) return axis.extent();
  // CSS Sizing §3.2: min/max-content as preferred *block* sizes behave
  // like auto. They do not impose a min-content constraint on the rows.
  if (!columns && mode != GridSizing::fit_content) return axis.extent();
  const bool width = columns == horizontal_;
  const auto style_size = width ? style_.preferred_size.width : style_.preferred_size.height;
  if (style_size > 0) return style_size;
  const float minimum = axis.min_extent();
  auto& max = width ? input_.constraints.max_size.width : input_.constraints.max_size.height;
  const float offered = fitted ? *spec_.item_inline_space : stack ? *spec_.stacking_inline_space : max;
  if (!fitted && (!stack || max == offered)) max = std::numeric_limits<float>::infinity();
  if (mode == GridSizing::min_content) return minimum;
  const float maximum = std::max(minimum, axis.extent());
  if (mode == GridSizing::max_content) return maximum;
  const auto room = stack_box_content_rect({.size = {offered, offered}}, style_).size;
  return std::clamp(width ? room.width : room.height, minimum, maximum);
}

// First measure the intrinsic size with an indefinite repeat basis.
// Freeze that size for layout, then expand and place again: negative lines,
// auto-fit occupancy and implicit tracks can all change with the count.
void Layout::resolve_intrinsic_repeats() {
  const bool in = spec_.columns.auto_repeat && !columns_.definite &&
                  (spec_.item_inline_space || t_.inline_sizing != GridSizing::automatic);
  const bool block = spec_.rows.auto_repeat && !rows_.definite &&
                     t_.block_sizing == GridSizing::fit_content;
  const bool fitted = spec_.item_inline_space && root_.grid_placement().aspect_ratio;
  const bool ratio = fitted || (!columns_.definite && !rows_.definite &&
                     t_.block_sizing == GridSizing::automatic && standalone_ratio(root_, input_));
  if (!in && !block && !ratio) return;
  auto& limits = input_.constraints;
  const auto original = limits;
  size_tracks();
  limits = original;
  if (horizontal_ ? in || ratio : block) limits.min_size.width = limits.max_size.width = box_.outer.width;
  if (horizontal_ ? block : in || ratio) limits.min_size.height = limits.max_size.height = box_.outer.height;
  // Freeze the intrinsic inline size, then let the preferred aspect ratio
  // supply a definite block size for row expansion and track distribution.
  if (fitted) finish_ratio_fit(limits, root_, style_, style_.padding, box_.outer, horizontal_);
  else if (ratio) transfer_ratio(limits, style_, style_.padding, *root_.grid_placement().aspect_ratio,
                            {horizontal_, !horizontal_});

  const auto* parent = input_.parent_tracks;
  spec_ = expand(t_, style_, limits, parent && parent->owner == &root_ ? parent : nullptr);
  plan_ = place_items(spec_, root_.children());
  columns_ = Axis(spec_.columns, plan_, true);
  rows_ = Axis(spec_.rows, plan_, false);
  for (auto& shifts : shifts_) shifts.clear();
  for (auto& group : dependent_baselines_) group.clear();
}

} // namespace cgpui::grid_detail
