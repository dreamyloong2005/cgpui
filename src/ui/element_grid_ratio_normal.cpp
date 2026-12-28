#include "element_grid_ratio_fit_internal.hpp"
#include "element_grid_limits_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {

// Grid §6.2: normal on a ratio-bearing block takes its inline size
// from available space, but does not demand stretch. Sizing §4.4
// transfers authored block bounds before the inline size becomes fixed.
void fit_normal_ratio(LayoutConstraints& limits, const GridTemplate& grid, const Element& item,
                      Size basis, bool& stretch_x, bool& stretch_y) {
  const bool width = grid.writing_mode == GridWritingMode::horizontal_tb;
  bool& fill = width ? stretch_x : stretch_y;
  auto& low = width ? limits.min_size.width : limits.min_size.height;
  auto& high = width ? limits.max_size.width : limits.max_size.height;
  const auto& p = item.grid_placement();
  if (!fill || low != high || !std::isfinite(high) || item.position() != Position::relative ||
      !(p.aspect_ratio->width > 0 && p.aspect_ratio->height > 0) ||
      (width ? p.limits.width_keyword : p.limits.height_keyword) != GridItemSizing::automatic ||
      alignment(grid, item, true) != GridAlign::normal) return;
  const auto* box = dynamic_cast<const StyledElement*>(unwrap(&item));
  if (!box) return;
  const auto& style = box->style();
  if (preferred_item_size(p, style, width, high)) return;
  if (preferred_item_size(p, style, !width, width ? basis.height : basis.width)) {
    // A percentage previously indefinite during track measurement can
    // now drive the transfer, exactly as a definite length does.
    low = 0;
    fill = false;
    return;
  }
  LayoutConstraints bounds;
  constrain_css_item(bounds, item, basis);
  const auto& min = bounds.min_size;
  const auto& max = bounds.max_size;
  low = high = std::clamp(high, width ? min.width : min.height, width ? max.width : max.height);
}

} // namespace cgpui::grid_detail
