#include "element_grid_visual_internal.hpp"

#include "cgpui/ui/grid_fieldset.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

static Rect inset(Rect box, EdgeSizes edge) {
  box.origin.x += edge.left;
  box.origin.y += edge.top;
  box.size.width = std::max(0.F, box.size.width - edge.left - edge.right);
  box.size.height = std::max(0.F, box.size.height - edge.top - edge.bottom);
  return box;
}

// The item paints and receives hits inside its border, not its margin.
std::optional<Rect> border_bounds(const StyledElement& element, bool grid_item) {
  auto bounds = element.layout_bounds();
  if (!bounds) return {};
  const auto* field = dynamic_cast<const GridFieldsetElement*>(&element);
  const auto m = field ? field->used_margin() : element.style().margin;
  if (!m.left && !m.right && !m.top && !m.bottom) return bounds;
  if (!field && !grid_item) {
    const auto* grid = dynamic_cast<const GridElement*>(&element);
    if (!grid || !grid->grid_template().automatic_minimum) return bounds;
  }
  return inset(*bounds, m);
}

std::optional<Rect> padding_bounds(const StyledElement& element, std::optional<Rect> border) {
  if (!border) return {};
  return inset(*border, element.style().border_width);
}

std::optional<Rect> containment_clip(const StyledElement& element, std::optional<Rect> bounds) {
  const auto* grid = dynamic_cast<const GridElement*>(&element);
  return grid && grid->grid_template().containment.paint ? padding_bounds(element, bounds) : std::nullopt;
}

} // namespace cgpui::grid_detail
