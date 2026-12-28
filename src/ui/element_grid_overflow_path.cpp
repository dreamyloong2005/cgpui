#include "element_grid_overflow_path_internal.hpp"
#include "element_grid_block_position_internal.hpp"
#include "element_grid_layer_index_internal.hpp"
#include "cgpui/ui/element_grid.hpp"

#include <typeinfo>

namespace cgpui::grid_detail {

OverflowPath OverflowPath::descend(const StyledElement& host, const Element& child,
                                   GridOverflowAxes overflow) const {
  const Axes ordinary{flow.x && overflow.x == GridOverflow::visible,
                      flow.y && overflow.y == GridOverflow::visible};
  // Custom elements own the layout of their descendants unless they
  // explicitly forward a static anchor. Stacking alone is not a CB.
  const bool establishes = typeid(host) != typeid(StyledElement) || establishes_block_cb(host) ||
      host.position() != Position::relative || host.style().transform != AffineTransform::identity();
  const auto local = establishes ? ordinary : containing;
  if (child.position() == Position::relative) return {ordinary, local};
  const auto absolute = exports_anchor(host, child) ? containing : local;
  return {absolute, absolute};
}

} // namespace cgpui::grid_detail
