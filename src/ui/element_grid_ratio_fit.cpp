#include "element_grid_ratio_fit_internal.hpp"
#include "element_grid_ratio_internal.hpp"
#include "element_grid_limits_internal.hpp"

#include <algorithm>
#include <cmath>
#include <typeinfo>

namespace cgpui::grid_detail {

// Grid §6.2, Sizing §4.2–4.4. The fitted inline size drives the block
// size, unless there is already a definite size or stretch on either
// axis. Neither the grid area nor the intrinsic minimum is a max-size.
std::optional<bool> fit_ratio_item(LayoutInput& input, const Element& item, Size basis,
                                   bool horizontal, ParentTracks& parent) {
  const auto& p = item.grid_placement();
  const auto* e = unwrap(&item);
  const float room = horizontal ? input.constraints.max_size.width : input.constraints.max_size.height;
  if (!std::isfinite(room) || !e || !p.aspect_ratio || p.aspect_ratio->width <= 0 ||
      p.aspect_ratio->height <= 0 || needs_item_keywords(p)) return {};
  const auto* grid = dynamic_cast<const GridElement*>(e);
  if (grid) {
    const auto& t = grid->grid_template();
    if (parent.owner != grid || horizontal != (t.writing_mode == GridWritingMode::horizontal_tb) ||
        t.shares_axis(true) || t.shares_axis(false) || t.block_sizing != GridSizing::automatic ||
        (t.inline_sizing != GridSizing::automatic && t.inline_sizing != GridSizing::inline_grid)) return {};
  } else if (!horizontal || typeid(*e) != typeid(StyledElement)) return {};
  std::optional<Style> resolved;
  const auto* style = limited_style(item, basis, resolved);
  // Sizing §5.2.1: during the row probe an unresolved percentage
  // does not supply a preferred size. A definite basis still wins.
  if (!style || preferred_item_size(p, *style, true, basis.width) ||
      preferred_item_size(p, *style, false, basis.height)) return {};

  // First transfer the authored block constraints to the inline axis.
  // The automatic block minimum may exceed a transferred inline maximum.
  auto& limits = input.constraints;
  limits = {};
  constrain_css_item(limits, item, basis);
  if (horizontal) limits.max_size.height = std::max(limits.min_size.height, style->max_size.height);
  else limits.max_size.width = std::max(limits.min_size.width, style->max_size.width);
  if (grid) {
    parent.item_inline_space = room;
    return false; // the child's intrinsic track pass owns the fit
  }

  float low, high;
  if (!Layout::block_width(*e, input, low, high, true)) return {};
  limits.min_size.width = limits.max_size.width = std::clamp(room, low, high);
  const Size natural = item.layout(input).size;
  finish_ratio_fit(limits, item, *style, layout_insets(*e, *style), natural, true);
  return true;
}

void finish_ratio_fit(LayoutConstraints& limits, const Element& item, const Style& style,
                      EdgeSizes insets, Size natural, bool horizontal) {
  const auto& p = item.grid_placement();
  // The fitted inline size now drives the same transfer and automatic
  // content floor as an equal definite inline size in fit_css_item().
  const auto floors = ratio_floors(item, {horizontal, !horizontal}, limits.max_size, horizontal);
  auto& low = horizontal ? limits.min_size.height : limits.min_size.width;
  auto& high = horizontal ? limits.max_size.height : limits.max_size.width;
  const float cap = high;
  if (horizontal ? floors.height : floors.width)
    low = std::max(low, horizontal ? natural.height : natural.width);
  transfer_ratio(limits, style, insets, *p.aspect_ratio, {horizontal, !horizontal});
  low = high = std::min(high, cap);
}

} // namespace cgpui::grid_detail
