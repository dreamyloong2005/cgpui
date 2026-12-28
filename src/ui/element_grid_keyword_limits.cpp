#include "element_grid_limits_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui::grid_detail {

bool needs_item_keywords(const GridPlacement& p) {
  const auto& s = p.limits;
  using K = GridItemSizing;
  return s.width_floor != GridAreaMinimum::none || s.height_floor != GridAreaMinimum::none ||
         p.min_width_max_content || p.min_height_max_content ||
         s.min_width_min_content || s.min_height_min_content ||
         s.width_keyword != K::automatic || s.height_keyword != K::automatic ||
         s.max_width_keyword != K::automatic || s.max_height_keyword != K::automatic;
}

std::optional<Style> clear_keyword_axis(Style* style, bool width) {
  if (!style) return {};
  Style saved = *style;
  (width ? style->preferred_size.width : style->preferred_size.height) = 0;
  (width ? style->percentage_size.width : style->percentage_size.height).reset();
  (width ? style->min_size.width : style->min_size.height) = 0;
  (width ? style->max_size.width : style->max_size.height) = std::numeric_limits<float>::infinity();
  return saved;
}

// Intrinsic sizes already include the non-content edges. Unlike a numeric
// content-box maximum, these limits must not add them a second time.
float keyword_maximum(GridItemSizing keyword, float basis, float small, float large) {
  using K = GridItemSizing;
  switch (keyword) {
    case K::min_content: return positive(small);
    case K::max_content: return positive(large);
    case K::fit_content: return positive(std::clamp(basis, small, large));
    case K::stretch: return std::max(0.F, basis);
    default: return std::numeric_limits<float>::infinity();
  }
}

const Style* apply_keyword_limits(const Style* base, LayoutConstraints keywords, std::optional<Style>& copy) {
  const auto& [floors, caps] = keywords;
  if (!floors.width && !floors.height && !std::isfinite(caps.width) && !std::isfinite(caps.height))
    return base;
  if (!copy) copy.emplace(base ? *base : Style{});
  if (floors.width) copy->min_size.width = floors.width;
  if (floors.height) copy->min_size.height = floors.height;
  if (std::isfinite(caps.width)) copy->max_size.width = caps.width;
  if (std::isfinite(caps.height)) copy->max_size.height = caps.height;
  return &*copy;
}

} // namespace cgpui::grid_detail
