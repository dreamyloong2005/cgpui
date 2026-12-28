#include "element_grid_ratio_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

// CSS Sizing §4.4: transfer the authored constraints, not the available
// space. A definite min or max wins over a conflicting transfer. Work
// from the original pair, never from a constraint just transferred back.
static void transfer_bounds(float& low, float& high, float maximum,
                            float other_min, float other_max, float inset,
                            float other_inset, double factor) {
  const auto converted = [&](float size) {
    return static_cast<float>(positive(size - other_inset) * factor + inset);
  };
  if (other_min > other_inset)
    low = std::max(low, std::min(converted(other_min), maximum));
  if (std::isfinite(other_max)) high = std::min(high, converted(other_max));
  high = std::max(low, high);
}

void transfer_ratio(LayoutConstraints& limits, const Style& style, EdgeSizes p, GridAspectRatio ratio,
                    RatioAxes definite) {
  if (!(ratio.width > 0 && ratio.height > 0)) return;
  auto& lo = limits.min_size;
  auto& hi = limits.max_size;
  const auto [x, y] = definite;
  if (x && y) return;
  const float dx = p.left + p.right + style.margin.left + style.margin.right;
  const float dy = p.top + p.bottom + style.margin.top + style.margin.bottom;
  const auto& min = style.min_size;
  const auto& max = style.max_size;
  if (x) {
    const float size = positive(hi.width - dx) * ratio.height / ratio.width + dy;
    lo.height = hi.height = std::clamp(size, lo.height, std::max(lo.height, max.height));
  } else if (y) {
    const float size = positive(hi.height - dy) * ratio.width / ratio.height + dx;
    lo.width = hi.width = std::clamp(size, lo.width, std::max(lo.width, max.width));
  } else {
    transfer_bounds(lo.width, hi.width, max.width, min.height, max.height, dx, dy,
                    static_cast<double>(ratio.width) / ratio.height);
    transfer_bounds(lo.height, hi.height, max.height, min.width, max.width, dy, dx,
                    static_cast<double>(ratio.height) / ratio.width);
  }
}

} // namespace cgpui::grid_detail
