#include "element_grid_limits_internal.hpp"
#include "element_grid_keyword_style_internal.hpp"
#include "element_grid_ratio_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui::grid_detail {

// Sizing §5: clear only the queried axis. Keep the fitted width for wrapping.
LayoutConstraints Layout::item_keywords(LayoutInput& input, const Element& element, const GridTemplate& grid,
                                        Size available, Size basis, RatioAxes floors, Size* fit_max) {
  using K = GridItemSizing;
  constexpr auto inf = std::numeric_limits<float>::infinity();
  const auto& p = element.grid_placement();
  const auto& sizes = p.limits;
  const auto* e = unwrap(&element);
  const auto* box = dynamic_cast<const StyledElement*>(e);
  KeywordStyle restore(box ? &box->grid_box_ : nullptr, box);
  LayoutConstraints keywords;
  const auto vertical = vertical_minimum(element, input.scale);
  for (bool x : {!vertical, vertical.has_value()}) {
    const auto keyword = x ? sizes.width_keyword : sizes.height_keyword;
    const auto maximum = x ? sizes.max_width_keyword : sizes.max_height_keyword;
    const bool ratio_floor = x ? floors.width : floors.height;
    const bool min = ratio_floor || (x ? sizes.min_width_min_content : sizes.min_height_min_content);
    const bool max = x ? p.min_width_max_content : p.min_height_max_content;
    auto& upper = x ? input.constraints.max_size.width : input.constraints.max_size.height;
    auto& lower = x ? input.constraints.min_size.width : input.constraints.min_size.height;
    if (keyword == K::stretch && std::isfinite(upper)) lower = upper;
    const auto floor = x ? sizes.width_floor : sizes.height_floor;
    const float room = x ? available.width : available.height;
    auto& lower_limit = x ? keywords.min_size.width : keywords.min_size.height;
    if (floor == GridAreaMinimum::stretch) lower_limit = positive(room);
    if (!min && !max && maximum == K::automatic && floor != GridAreaMinimum::fit_content &&
        (keyword == K::automatic || keyword == K::stretch)) continue;

    auto probe = input;
    constrain_css_item(probe.constraints, element, basis, keywords);
    auto& limits = probe.constraints;
    (x ? limits.min_size.width : limits.min_size.height) = 0;
    (x ? limits.max_size.width : limits.max_size.height) = inf;
    Style* style = box ? box->grid_box_.get() : nullptr;
    auto saved = clear_keyword_axis(style, x);
    const float delta = isolate_signed_margin(style, x);
    float small, large;
    if (const auto* child = dynamic_cast<const GridElement*>(e); child && x) {
      auto nested_style = container_style(*child, probe);
      Layout nested(*child, probe, std::move(nested_style));
      large = nested.intrinsic_width(small);
    } else if (!(x && block_width(*e, probe, small, large))) {
      const auto size = e->layout(probe).size;
      large = x ? size.width : size.height;
      small = vertical ? (x ? large : std::clamp(*vertical, 0.F, large))
                       : (x ? minimum_width(e, large, input.scale) : large);
    }
    if (style) *style = std::move(*saved);
    small += delta;
    large += delta;
    (x ? keywords.max_size.width : keywords.max_size.height) = keyword_maximum(maximum, room, small, large);
    if (floor == GridAreaMinimum::fit_content) {
      lower_limit = area_minimum(floor, room, small, large);
      if (fit_max && !std::isfinite(room)) (x ? fit_max->width : fit_max->height) = positive(large);
    }
    if (min || max) {
      if (style && !ratio_floor)
        (x ? style->min_size.width : style->min_size.height) = positive(max ? large : small);
      else lower = std::max(lower, max ? large : small);
    }
    if (keyword == K::min_content) lower = upper = small;
    if (keyword == K::max_content) lower = upper = large;
    if (keyword == K::fit_content) lower = upper = std::clamp(upper, small, large);
    if (upper < 0 && delta < 0) {
      const bool reverse = grid.axis_reversed(x == (grid.writing_mode == GridWritingMode::horizontal_tb));
      trim_signed_margin(style->margin, x, reverse, upper);
      lower = upper = 0;
    }
  }
  restore.commit();
  return keywords;
}

} // namespace cgpui
