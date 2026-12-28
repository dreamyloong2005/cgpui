#pragma once

#include "element_grid_fragment_viewport_internal.hpp"

namespace cgpui::grid_detail {

// Outer Grid border-box placement and the ancestor's independent
// clip. Child tracks are always paginated in content coordinates.
struct FragmentHost {
  FragmentViewport viewport;
  double position;
  float before, after;

  FragmentHost(const GridElement&, const GridLayout&, GridFragmentContext, FragmentAxis&);
  Result<void> finish(const FragmentAxis&, double content_end, FragmentWriter&) const;
 private:
  Result<void> limit(const FragmentAxis&, FragmentWriter&) const;
};

} // namespace cgpui::grid_detail
