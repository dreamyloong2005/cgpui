#include "element_flex_stretch_internal.hpp"

#include "element_grid_layout_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui {

LayoutConstraints flex_stretch_constraints(
    const Element& child, bool row, const Style& parent, LayoutConstraints constraints) {
  if (child.position() == Position::absolute || child.position() == Position::fixed)
    return {};
  auto basis = resolve_stack_box({}, parent, constraints).content;
  constexpr auto indefinite = std::numeric_limits<float>::infinity();
  if (parent.preferred_size.width <= 0 && constraints.min_size.width != constraints.max_size.width)
    basis.width = indefinite;
  if (parent.preferred_size.height <= 0 && constraints.min_size.height != constraints.max_size.height)
    basis.height = indefinite;

  // Flexbox §9.2: a definite single line gives auto cross sizes a definite
  // available size, even during the intrinsic main-size measurement. Do not
  // pass an available main size to an auto grid: it must measure its tracks.
  LayoutConstraints result;
  const float cross = row ? basis.height : basis.width;
  if (std::isfinite(cross) && grid_detail::stretches(GridAlign::normal, &child, !row)) {
    (row ? result.min_size.height : result.min_size.width) = cross;
    result.max_size = row ? Size{indefinite, cross} : Size{cross, indefinite};
  }
  grid_detail::constrain_css_item(result, child, basis);
  return result;
}

void flex_stretch_size(const Element& child, bool row, Size& size, float cross) {
  // The line can also become definite from its largest item (§9.4). The
  // resulting used cross size, not the earlier intrinsic probe, is the
  // percentage basis for descendants during the final layout.
  if (grid_detail::stretches(GridAlign::normal, &child, !row)) {
    LayoutConstraints limits;
    grid_detail::constrain_css_item(limits, child);
    if (row) size.height = std::clamp(cross, limits.min_size.height, limits.max_size.height);
    else size.width = std::clamp(cross, limits.min_size.width, limits.max_size.width);
  }
}

void flex_clamp_main(const Element& child, bool row, Size& size) {
  // Clamp the distributed main size to the item's limits, but not its
  // preferred size: a definite flex basis can still grow or shrink.
  if (const auto* s = grid_detail::box_style(grid_detail::unwrap(&child))) {
    const float low = row ? s->min_size.width : s->min_size.height;
    const float high = row ? s->max_size.width : s->max_size.height;
    auto& main = row ? size.width : size.height;
    main = std::clamp(main, low, std::max(low, high));
  }
}

} // namespace cgpui
