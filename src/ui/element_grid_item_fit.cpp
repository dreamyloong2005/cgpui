#include "element_grid_limits_internal.hpp"

#include <algorithm>
#include <limits>
#include <typeinfo>
#include <utility>

namespace cgpui::grid_detail {

// Grid §6.2: an auto, non-stretched item gets a fit-content size. The
// grid area supplies available space, NOT a max-width. A specified cap
// can still shrink the result below min-content in constrain_css_item.
// Return true only if measurement could have overwritten child geometry.
bool fit_auto_inline(LayoutInput& input, const Element& item, Size basis, bool width, ParentTracks* parent) {
  const auto& p = item.grid_placement();
  const auto keyword = width ? p.limits.width_keyword : p.limits.height_keyword;
  if (keyword != GridItemSizing::automatic || p.aspect_ratio) return false;
  const auto* e = unwrap(&item);
  const auto* grid = dynamic_cast<const GridElement*>(e);
  constexpr auto inf = std::numeric_limits<float>::infinity();
  auto& limits = input.constraints;
  if (grid) {
    const auto& child = grid->grid_template();
    if (width != (child.writing_mode == GridWritingMode::horizontal_tb) || child.shares_axis(true) ||
        (child.inline_sizing != GridSizing::automatic && child.inline_sizing != GridSizing::inline_grid &&
         child.inline_sizing != GridSizing::fit_content)) return false;
    if (parent && parent->owner == grid) {
      // Reuse the child's own intrinsic pass, including an offer of zero.
      auto& room = width ? limits.max_size.width : limits.max_size.height;
      parent->item_inline_space = std::exchange(room, inf);
      return false;
    }
  }
  if (!width || (!grid && typeid(*e) != typeid(StyledElement))) return false;
  auto probe = input;
  constrain_css_item(probe.constraints, item, basis);
  probe.constraints.min_size.width = 0;
  probe.constraints.max_size.width = inf;
  float small, large;
  if (grid) {
    auto style = container_style(*grid, probe);
    large = Layout(*grid, probe, std::move(style)).intrinsic_width(small);
  } else if (!Layout::block_width(*e, probe, small, large)) {
    return false;
  }
  limits.min_size.width = limits.max_size.width = std::clamp(limits.max_size.width, small, std::max(small, large));
  return true;
}

} // namespace cgpui::grid_detail
