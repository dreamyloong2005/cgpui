#include "element_flex_cyclic_internal.hpp"
#include "element_grid_layout_internal.hpp"

namespace cgpui::flex_detail {

bool depends_on_inline_size(const Item& item, bool horizontal) {
  const auto& b = item.props.basis;
  if (b.percentage || b.percent != 0 || b.calculation || b.kind == FlexBasisKind::stretch ||
      b.kind == FlexBasisKind::fit_content) return true;
  const auto& l = item.node->grid_placement().limits;
  const auto relative = [](const auto& value) { return value && value->has_percentage(); };
  if (relative(horizontal ? l.width : l.height) || relative(horizontal ? l.min_width : l.min_height) ||
      relative(horizontal ? l.max_width : l.max_height)) return true;
  const auto* style = grid_detail::box_style(grid_detail::unwrap(item.node));
  return style && (horizontal ? style->percentage_size.width : style->percentage_size.height).has_value();
}

} // namespace cgpui::flex_detail
