#include "element_grid_overflow_policy_internal.hpp"
#include "element_grid_visual_internal.hpp"

#include "cgpui/ui/element_grid.hpp"

namespace cgpui::grid_detail {

GridOverflowAxes overflow_axes(const Element& box, const Style* style) {
  if (const auto& axes = box.grid_placement().overflow) return axes->computed();
  if (const auto* grid = dynamic_cast<const GridElement*>(&box)) {
    if (const auto& axes = grid->grid_template().overflow) return axes->computed();
  }
  if (style && style->overflow == Overflow::hidden) return {GridOverflow::hidden, GridOverflow::hidden};
  return {};
}

bool scrollable(const Element& box, const Style* style, bool width) {
  const auto& p = box.grid_placement();
  if (const auto& flag = width ? p.scrollable_x : p.scrollable_y) return *flag;
  return overflow_axes(box, style).scrollable();
}

bool separates_clip(const StyledElement& box) {
  // An explicit visible pair also needs the layer pass if it overrides
  // the host's hidden clip. Paint the border separately from descendants.
  return box.style().overflow == Overflow::hidden || overflow_axes(box, &box.style()).clips();
}

std::optional<Rect> overflow_clip(const StyledElement& box) {
  const auto& style = box.style();
  const auto axes = overflow_axes(box, &style);
  if (!axes.clips()) return {};
  auto clip = style.clip_rect ? style.clip_rect : padding_bounds(box, border_bounds(box, true));
  if (!clip) return {};
  // clip visible and visible clip are the only one-axis clips. Keep the
  // open dimension finite for Rect intersection and affine transforms.
  constexpr float edge = 1e30F; // leave headroom for high-DPI framebuffer scaling
  if (axes.x == GridOverflow::visible) {
    clip->origin.x = -edge;
    clip->size.width = 2 * edge;
  }
  if (axes.y == GridOverflow::visible) {
    clip->origin.y = -edge;
    clip->size.height = 2 * edge;
  }
  return clip;
}

} // namespace cgpui::grid_detail
