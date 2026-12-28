#pragma once

#include "cgpui/core/geometry.hpp"

#include <cstddef>
#include <vector>

namespace cgpui {

// Window logical coordinates before clipping and paint transforms.
struct FlexItemSample {
  Rect bounds; // Placed border box, including relative positioning.
  int order = 0;
  float margin_before = 0, margin_after = 0; // Used margins from main start to end.
  bool auto_before = false, auto_after = false;
};

struct FlexLineSample {
  Rect bounds; // Full main extent of the content box, not the union of the items.
  float free_space = 0; // Signed remainder after flex sizing, before auto margins.
  float auto_margin = 0; // Share per automatic main-axis margin.
  float spacing = 0; // Fixed gap plus distributed spacing, excluding margins.
  std::vector<FlexItemSample> items; // Placement order. A strut-only line is empty.
};

struct FlexSample {
  std::size_t node = 0; // Index in the same FrameSample.
  Rect content;
  bool horizontal = false; // Main axis is horizontal.
  bool main_reversed = false, cross_reversed = false; // Start at the right or bottom.
  float gap = 0, line_gap = 0;
  std::vector<FlexLineSample> lines; // From cross start, after wrapping and alignment.
};

} // namespace cgpui
