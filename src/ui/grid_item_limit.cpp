#include "cgpui/ui/grid_item_limits.hpp"
#include "element_grid_internal.hpp"

namespace cgpui {

bool GridItemLimit::has_percentage() const {
  return percent.has_value() || calculation;
}

// Callers handle cyclic percentages before resolving the expression.
// A negative intermediate value is legal; clamp only the final size.
float GridItemLimit::resolve(float basis) const {
  if (!has_percentage()) return grid_detail::positive(pixels);
  return grid_detail::breadth(GridTrack::Kind::percentage, percent.value_or(0),
                              basis, pixels, calculation);
}

} // namespace cgpui
