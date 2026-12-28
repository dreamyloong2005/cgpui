#include "element_grid_limits_internal.hpp"

#include <cmath>
#include <limits>

namespace cgpui::grid_detail {

bool percentage_item_size(const GridPlacement& p, const Style& style, bool width) {
  if ((width ? p.limits.width_keyword : p.limits.height_keyword) != GridItemSizing::automatic)
    return false;
  const auto& size = width ? p.limits.width : p.limits.height;
  if (size) return size->has_percentage();
  return (width ? style.percentage_size.width : style.percentage_size.height).has_value();
}

// CSS Sizing §5.2.1: a cyclic percentage in a preferred size makes the
// *entire* size auto for intrinsic contributions, even calc(0% + 10px).
// Keep authored zero distinct from auto once the grid area is definite.
std::optional<float> preferred_item_size(const GridPlacement& p, const Style& style,
                                         bool width, float basis) {
  if ((width ? p.limits.width_keyword : p.limits.height_keyword) != GridItemSizing::automatic)
    return {};
  if (const auto& size = width ? p.limits.width : p.limits.height) {
    if (size->has_percentage() && !std::isfinite(basis)) return {};
    return size->resolve(basis);
  }
  if (width ? p.zeros.width : p.zeros.height) return 0;
  const auto percent = width ? style.percentage_size.width : style.percentage_size.height;
  if (percent && std::isfinite(basis)) return positive(*percent / 100 * basis);
  const float preferred = width ? style.preferred_size.width : style.preferred_size.height;
  if (preferred > 0) return preferred;
  return {};
}

bool transfers_width(const GridPlacement& p, const Style& s) {
  constexpr auto indefinite = std::numeric_limits<float>::infinity();
  return p.aspect_ratio && p.aspect_ratio->width > 0 && p.aspect_ratio->height > 0 &&
         p.limits.width_keyword == GridItemSizing::automatic && !percentage_item_size(p, s, true) &&
         !preferred_item_size(p, s, true, indefinite) && preferred_item_size(p, s, false, indefinite);
}

} // namespace cgpui::grid_detail
