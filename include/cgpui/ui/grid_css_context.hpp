#pragma once

#include "cgpui/core/geometry.hpp"
#include "cgpui/ui/grid_justify_items.hpp"
#include "cgpui/ui/grid_writing_mode.hpp"

#include <optional>

namespace cgpui {

// L1/2 syntax by default. Level 3 syntax is opt-in for both display contexts.
enum class GridCssProfile { grid, lanes, non_lanes };
struct GridCssContext {
  float em = 16, rem = 16, ex = 8, ch = 8;
  float viewport_width = 0, viewport_height = 0;
  int sibling_index = 1, sibling_count = 1;
  // Legacy physical query-container axes. Zero means no eligible container.
  float container_width = 0, container_height = 0;
  GridCssProfile profile = GridCssProfile::grid;
  // CSS Values 4: font metrics in logical px; use the host's measured
  // metrics for a custom font. Absent ideograph advances use one em.
  float rex = 8, rch = 8, cap = 11, rcap = 11, lh = 19.2F, rlh = 19.2F;
  std::optional<float> ic, ric;
  // viewport_width/height denote the large viewport. When UI chrome
  // does not change the viewport all three variants use the same size.
  std::optional<Size> small_viewport, dynamic_viewport;
  // Explicit overrides also represent zero-sized query containers.
  std::optional<float> query_width, query_height;
  GridWritingMode inherited_writing_mode = GridWritingMode::horizontal_tb;
  bool inherited_rtl = false;
  GridTextOrientation inherited_text_orientation = GridTextOrientation::mixed;
  GridJustifyItems inherited_justify_items;
};

} // namespace cgpui
