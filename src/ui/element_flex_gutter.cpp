#include "element_flex_gutter_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

// CSS Overflow §4.1: classic scrollbars consume space inside the padding
// edge. An auto size stays indefinite, but its future clamp and available
// size must be in the same (gutter-free) space as line collection.
float reserve_gutter(float& size, Dimension& dimension, Axis axis, Size gutters, LayoutConstraints& limits) {
  const float request = extent(gutters, axis);
  if (!(request > 0)) return 0;
  auto& maximum = axis.horizontal ? limits.max_size.width : limits.max_size.height;
  auto& minimum = axis.horizontal ? limits.min_size.width : limits.min_size.height;
  const float cap = std::isfinite(size) ? size : std::min(dimension.high, maximum - dimension.inset);
  const float amount = std::min(request, std::max(0.f, cap));
  if (std::isfinite(size)) {
    size -= amount;
  } else {
    dimension.low = std::max(0.f, dimension.low - amount);
    dimension.high = std::max(0.f, dimension.high - amount);
    minimum = std::max(0.f, minimum - amount);
    maximum = std::max(0.f, maximum - amount);
  }
  return amount;
}

} // namespace cgpui::flex_detail
