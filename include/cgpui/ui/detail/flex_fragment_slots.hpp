#pragma once

#include "cgpui/ui/grid_breaks.hpp"

#include <vector>

namespace cgpui { class Element; }
namespace cgpui::flex_detail {
struct FragmentContext;
// Stored in order-modified document order. Values are relative to the
// content box's flex-start, before relative positioning or any translation.
struct FragmentSlot {
  float start, end;
  bool first_on_line;
  GridBreaks breaks;
  const Element* node; // Non-owning identity; only looked up after layout.
  float border_start, border_end, start_margin, end_margin; // Logical block coordinates.
};
struct FragmentSlots {
  float origin = 0, extent = 0; // Logical block coordinates inside the border box.
  std::vector<FragmentSlot> items;
};

} // namespace cgpui::flex_detail
