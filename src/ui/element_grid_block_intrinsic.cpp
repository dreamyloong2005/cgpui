#include "element_grid_layout_internal.hpp"
#include "element_grid_descendant_image_internal.hpp"

#include <algorithm>
#include <typeinfo>

namespace cgpui::grid_detail {

// In-flow blocks stack vertically: their inline contributions are maxima,
// not sums. In particular, a block between two Grids neither turns its
// contents into one unbreakable run nor passes on subgrid ownership.
bool Layout::block_width(const Element& element, LayoutInput input, float& minimum, float& maximum,
                         bool fit_ratio) {
  // Only handle the built-in block stack. Widgets deriving from StyledElement
  // can implement entirely different layout and intrinsic measurements.
  if (typeid(element) != typeid(StyledElement)) return false;
  const auto& block = static_cast<const StyledElement&>(element);
  const auto& style = block.style();
  // Percentage-sized replaced descendants must keep the definite height
  // supplied by the feedback pass (layout_grid_block_child).
  if (!fit_ratio && (block.children().empty() || style.preferred_size.width > 0 || has_ratio(element) ||
      input.constraints.min_size.width == input.constraints.max_size.width))
    return false;
  const auto limits = input.constraints;
  input.constraints = {};
  input.parent_tracks = nullptr;
  const auto inherited = block.child_text_style();
  float small = 0, large = 0;
  for (const auto& child : block.children()) {
    if (!child || child->position() != Position::relative) continue;
    child->inherit_text_style(inherited);
    resolve_item_edges(*child, 0, true);
    float low, high;
    if (const auto* grid = dynamic_cast<const GridElement*>(child.get())) {
      auto probe = input;
      auto box = container_style(*grid, probe);
      high = Layout(*grid, probe, std::move(box)).intrinsic_width(low);
    } else if (!block_width(*child, input, low, high)) {
      high = child->layout(input).size.width;
      low = minimum_width(child.get(), high, input.scale);
    }
    small = std::max(small, low);
    large = std::max(large, high);
  }
  maximum = resolve_stack_box({large, 0}, style, limits).outer.width;
  minimum = std::min(maximum, resolve_stack_box({small, 0}, style, limits).outer.width);
  return true;
}

} // namespace cgpui::grid_detail
