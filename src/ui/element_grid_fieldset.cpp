#include "element_grid_fieldset_internal.hpp"
#include "element_grid_visual_internal.hpp"

#include <utility>

namespace cgpui {
namespace {

Style frame(Style style) {
  style.padding = {};
  style.overflow = Overflow::visible;
  return style;
}

Style projected_box(const Style& source) {
  Style box;
  box.preferred_size = source.preferred_size;
  box.percentage_size = source.percentage_size;
  box.min_size = source.min_size;
  box.max_size = source.max_size;
  box.padding = source.padding;
  box.overflow = source.overflow;
  box.border_radius = source.border_radius;
  // Use external insets for the containing fieldset. This lets the normal
  // Grid algorithm size the anonymous box and propagate subgrid edges
  // without painting the outer border or background a second time.
  const auto& m = source.margin;
  const auto& b = source.border_width;
  box.margin = {m.top + b.top, m.right + b.right, m.bottom + b.bottom, m.left + b.left};
  return box;
}

GridTemplate content_grid(GridTemplate grid) {
  // The outer inline-block shrink-wraps; its content uses a block Grid.
  if (grid.inline_sizing == GridSizing::inline_grid) grid.inline_sizing = GridSizing::fit_content;
  return grid;
}

} // namespace

GridFieldsetElement::GridFieldsetElement(GridTemplate grid, Style box, std::vector<AnyElement> content)
    : StyledElement(frame(box), std::make_unique<GridElement>(
          content_grid(std::move(grid)), StyleState{.base = projected_box(box)}, std::move(content))) {}

GridElement& GridFieldsetElement::content() { return dynamic_cast<GridElement&>(*child()); }
const GridElement& GridFieldsetElement::content() const { return dynamic_cast<const GridElement&>(*child()); }

void GridFieldsetElement::inherit_text_style(const Style& source) {
  StyledElement::inherit_text_style(source);
  content().inherit_text_style(child_text_style());
}

LayoutOutput GridFieldsetElement::layout(LayoutInput input) const {
  const auto result = content().layout(input);
  set_layout_bounds({result.origin, result.size});
  return result;
}

std::optional<Rect> GridFieldsetElement::content_bounds() const {
  return grid_detail::border_bounds(content(), true);
}

EdgeSizes GridFieldsetElement::used_margin() const {
  const auto& m = content().style().margin;
  const auto& b = style().border_width;
  return {m.top - b.top, m.right - b.right, m.bottom - b.bottom, m.left - b.left};
}

void grid_detail::project_fieldset_edges(const Element& element, EdgeSizes& used, const GridEdgeSizes& css) {
  if (const auto* field = dynamic_cast<const GridFieldsetElement*>(&element)) {
    const auto& b = field->style().border_width;
    if (css.top) used.top += b.top;
    if (css.right) used.right += b.right;
    if (css.bottom) used.bottom += b.bottom;
    if (css.left) used.left += b.left;
  }
}

} // namespace cgpui
