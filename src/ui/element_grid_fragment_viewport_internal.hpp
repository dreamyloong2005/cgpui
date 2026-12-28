#pragma once

#include "element_grid_fragment_items_internal.hpp"

namespace cgpui::grid_detail {

bool needs_fragment_viewport(const FragmentAxis&, const FragmentItem&);

// Destination interval along the flow, continuous coordinates across it.
// A nested viewport owns only the suffix emitted by its descendants.
struct FragmentViewport {
  double start, end;
  float cross, breadth;
  std::size_t first_slice, first_fill;
  bool along, across;
  double deferred = 0;
  std::vector<std::pair<double, double>> tracks; // Final destinations for absolute containing blocks.

  double ceiling(const FragmentAxis&) const;
  void clip(const FragmentAxis&, GridFragmentFlow&) const;
};

} // namespace cgpui::grid_detail
