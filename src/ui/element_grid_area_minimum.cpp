#include "element_grid_limits_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {

// Area-dependent minimums target the margin box. The fit-content
// minimum follows the constraint when measuring intrinsic contributions;
// for stretch an indefinite area imposes no floor.
float area_minimum(GridAreaMinimum mode, float basis, float small, float large) {
  if (mode == GridAreaMinimum::stretch) return positive(basis);
  if (mode == GridAreaMinimum::fit_content)
    return positive(std::isfinite(basis) ? std::clamp(basis, small, large) : small);
  return 0;
}

void set_css_minimum(Contribution& c, const Element& element, bool width, Size fit_max) {
  set_content_minimum(c, element, width);
  const auto& s = element.grid_placement().limits;
  const auto floor = width ? s.width_floor : s.height_floor;
  if (floor == GridAreaMinimum::fit_content) {
    // The indefinite probe used the minimum floor. Restore the maximum
    // separately so fixed preferred sizes don't erase the other endpoint.
    c.minimum = c.min_content;
    c.max_content = std::max(c.max_content, width ? fit_max.width : fit_max.height);
  } else if (floor == GridAreaMinimum::stretch && c.minimum < 0) {
    c.minimum = c.outer_floor;
  }
}

} // namespace cgpui::grid_detail
