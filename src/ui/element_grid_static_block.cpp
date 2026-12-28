#include "element_grid_static_block_internal.hpp"
#include "element_grid_alignment_internal.hpp"

#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_template.hpp"

namespace cgpui::grid_detail {

// An ordinary horizontal block doesn't propagate the ancestor Grid's
// place-items to its own children. Resolve auto against normal instead.
const GridTemplate& static_block_style(bool rtl) {
  static const auto forward = GridTemplate::css();
  static const auto reverse = [] {
    auto style = GridTemplate::css();
    style.rtl = true;
    return style;
  }();
  return rtl ? reverse : forward;
}

// Position §5: with both insets definite, start and end follow the
// absolute CB. The subject's self-start and self-end inherit writing
// context from its parent, even if an outer Grid resolves its lines.
GridAlign StaticAnchor::inset_alignment(GridAlign value, const GridTemplate& t,
                                        const SubjectStyle& p, bool columns) const {
  const auto& cb = block_width ? static_block_style(cb_rtl) : t;
  if (!grid && (!block_width || p.rtl || block_rtl == cb_rtl))
    return logical_alignment(value, cb, p, columns);
  const auto& parent = grid ? grid->grid_template() : static_block_style(block_rtl);
  // Inherit computed direction, not used_rtl(): the child can override
  // upright or switch back to a horizontal writing mode.
  const GridPlacement inherited{.writing_mode = p.writing_mode.value_or(parent.writing_mode),
                                .rtl = p.rtl.value_or(parent.rtl),
                                .text_orientation = p.text_orientation.value_or(parent.text_orientation)};
  return logical_alignment(value, cb, inherited, columns);
}

// Position §3.5.2: a block's static-position rectangle spans its
// content width at the hypothetical block-start and has zero height.
Rect StaticAnchor::block_rect() const {
  return {*point, {*block_width, 0}};
}

Point StaticAnchor::block_origin(Size size, GridAlign x, GridAlign y, Point offset,
                                 Edges limit_x, Edges limit_y) const {
  const auto [p, room] = block_rect();
  const PositionedAxis ax{false, false, block_rtl, false, false, true};
  const PositionedAxis ay{false, false, false, false, false, false};
  return {offset.x + ax.position(x, p.x - offset.x, room.width, size.width, limit_x),
          offset.y + ay.position(y, p.y - offset.y, room.height, size.height, limit_y)};
}

} // namespace cgpui::grid_detail
