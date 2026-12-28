#include "element_grid_fragment_fill_internal.hpp"
#include "element_grid_block_breaks_internal.hpp"
#include "element_grid_overflow_policy_internal.hpp"
#include "element_grid_visual_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

// Grid §6.4: item margins do not collapse. A negative start margin
// projects the border past the start of the item's fragment, not onto
// a previous page. Extend only its first paint source and translation;
// its end edge, break selection and track allocation stay unchanged.
void include_start_margin(const FragmentAxis& axis, const Element& element,
                          const FragmentItem& item, GridItemSlice& first) {
  if (axis.start(first.clip, item.bounds) != 0 || !axis.extent(first.clip)) return;
  auto* box = dynamic_cast<const StyledElement*>(&element);
  float offset = 0;
  while (box) {
    const auto border = border_bounds(*box, true);
    if (!border) break;
    offset = std::min(offset, axis.start(*border, item.bounds));
    // Follow the leading block chain, never an exported absolute box
    // or a later sibling that will begin on another page.
    if (axis.width || axis.reversed || !break_stack(*box) || box->flex_item().containment.paint ||
        overflow_axes(*box, &box->style()).y != GridOverflow::visible) break;
    const auto& children = box->children();
    auto child = std::ranges::find_if(children, [](const auto& c) {
      return c && c->position() == Position::relative;
    });
    box = child == children.end() ? nullptr : dynamic_cast<const StyledElement*>(child->get());
  }
  if (!offset) return;
  auto& r = first.clip;
  if (!axis.reversed) (axis.width ? r.origin.x : r.origin.y) += offset;
  (axis.width ? r.size.width : r.size.height) -= offset;
  first.offset += offset;
}

} // namespace cgpui::grid_detail
