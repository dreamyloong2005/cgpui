#pragma once

#include "cgpui/ui/flex_style.hpp"
#include "cgpui/ui/grid_writing_mode.hpp"

#include <cstddef>

namespace cgpui::flex_detail {

struct Axis {
  bool horizontal = false;
  bool reversed = false;      // flex-start at the physical right/bottom edge
  bool flow_reversed = false; // flex-start opposite the logical start edge
  bool inline_axis = false;
  bool line_left_bottom = false;
};

struct Axes {
  Axis main, cross;
};

struct Distribution {
  float start = 0, between = 0;
};

[[nodiscard]] Axes axes(const FlexStyle& style);
[[nodiscard]] FlexWritingMode writing_mode(GridWritingMode mode);

// Signed distances measured from flex-start. Fixed gaps are not part of
// between. The caller resolves sizing, auto margins and baseline groups.
[[nodiscard]] Distribution distribute(FlexAlign alignment, float free_space,
                                      std::size_t count, Axis axis, bool safe);
[[nodiscard]] float offset(FlexAlign alignment, float free_space, Axis axis,
                           bool safe, bool self_reversed);

} // namespace cgpui::flex_detail
