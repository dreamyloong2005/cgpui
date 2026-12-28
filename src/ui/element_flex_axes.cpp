#include "element_flex_axes_internal.hpp"

#include <cmath>

namespace cgpui::flex_detail {

FlexWritingMode writing_mode(GridWritingMode mode) {
  using W = FlexWritingMode;
  switch (mode) {
    case GridWritingMode::vertical_lr: return W::vertical_lr;
    case GridWritingMode::vertical_rl: return W::vertical_rl;
    case GridWritingMode::sideways_lr: return W::sideways_lr;
    case GridWritingMode::sideways_rl: return W::sideways_rl;
    default: return W::horizontal_tb;
  }
}

Axes axes(const FlexStyle& style) {
  using W = FlexWritingMode;
  using F = FlexFlow;
  const auto mode = style.writing_mode;
  const bool horizontal = mode == W::horizontal_tb;
  // Writing Modes §5.1, §6.4: upright changes the used direction only in
  // vertical typographic modes. Sideways lines have horizontal typography.
  const bool vertical_type = mode == W::vertical_rl || mode == W::vertical_lr;
  const bool rtl = style.rtl && !(vertical_type && style.upright);
  const bool bottom = mode == W::sideways_lr;
  const bool right = mode == W::vertical_rl || mode == W::sideways_rl;
  const bool row = style.direction == F::row || style.direction == F::row_reverse;
  const bool reverse = style.direction == F::row_reverse || style.direction == F::column_reverse;
  const bool wrap_reverse = style.wrap == FlexWrap::wrap_reverse;
  const auto make = [&](bool line, bool flip) {
    const bool logical_reverse = line ? rtl != bottom : right;
    return Axis{line == horizontal, logical_reverse != flip, flip, line, line && bottom};
  };
  return {make(row, reverse), make(!row, wrap_reverse)};
}

float offset(FlexAlign alignment, float free_space, Axis axis, bool safe, bool self_reversed) {
  using A = FlexAlign;
  if (!std::isfinite(free_space)) return 0;
  // Explicit safety falls back to logical start even when the flex
  // direction is reversed. Distributions have their own fallbacks.
  if (safe && free_space < 0) return axis.flow_reversed ? free_space : 0;
  switch (alignment) {
    case A::center: return free_space / 2;
    case A::flex_end: return free_space;
    case A::start: return axis.flow_reversed ? free_space : 0;
    case A::end: return axis.flow_reversed ? 0 : free_space;
    case A::self_start: return axis.reversed != self_reversed ? free_space : 0;
    case A::self_end: return axis.reversed == self_reversed ? free_space : 0;
    case A::left:
    case A::right: {
      // CSS Align §4.1: physical left/right or line-left/right, falling
      // back to logical start when neither is parallel to the flex axis.
      if (!axis.horizontal && !axis.inline_axis) return axis.flow_reversed ? free_space : 0;
      const bool far = (alignment == A::right) != axis.line_left_bottom;
      return axis.reversed != far ? free_space : 0;
    }
    default: return 0;
  }
}

Distribution distribute(FlexAlign alignment, float free_space, std::size_t count,
                        Axis axis, bool safe) {
  using A = FlexAlign;
  if (!count || !std::isfinite(free_space)) return {};
  const float n = static_cast<float>(count);
  switch (alignment) {
    // Flex lines have no shared content-baseline context. CSS Align
    // falls back to safe start/end (logical, not flex-start/flex-end).
    case A::baseline:
    case A::last_baseline:
      return {offset(alignment == A::baseline ? A::start : A::end,
                     free_space, axis, true, axis.reversed), 0};
    case A::space_between:
      // With fewer than two subjects or overflow, fall back to safe flex-start.
      if (count < 2 || free_space <= 0) return {};
      return {0, free_space / (n - 1)};
    case A::space_around:
    case A::space_evenly: {
      // The fallback here is safe center, not unsafe center.
      if (free_space <= 0) return {};
      if (count == 1) return {free_space / 2, 0};
      if (alignment == A::space_around) return {free_space / n / 2, free_space / n};
      const float gap = free_space / (n + 1);
      return {gap, gap};
    }
    default: return {offset(alignment, free_space, axis, safe, axis.reversed), 0};
  }
}

} // namespace cgpui::flex_detail
