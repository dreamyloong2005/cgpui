#pragma once

#include "element_grid_model_internal.hpp"
namespace cgpui::grid_detail {

// Local logical coordinates, before translating the element to root
// coordinates. Do not recover the inset by subtracting rounded rectangles.
struct FragmentAllocation {
  Element* element;
  Range range;
  float size, inset, shift;
};

struct FragmentItem {
  std::size_t index, first;
  Rect bounds;
  const GridElement* grid;
  const struct FragmentSources* nested;
  float size, inset, shift;
};

} // namespace cgpui::grid_detail
