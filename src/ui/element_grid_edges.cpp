#include "element_grid_layout_internal.hpp"
#include "element_grid_fieldset_internal.hpp"
#include "element_grid_flex_box_internal.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui::grid_detail {
static bool declared(const GridEdgeSizes& e) {
  return e.top || e.right || e.bottom || e.left;
}

void resolve_edges(EdgeSizes& used, const GridEdgeSizes& css, Size basis, bool allow_signed) {
  const auto apply = [&](float& side, const std::optional<GridEdgeLength>& value, float extent) {
    if (!value) return;
    const auto total = value->calculation ? value->calculation.resolve(extent)
        : value->pixels + static_cast<double>(extent) * value->percent / 100;
    constexpr double max = std::numeric_limits<float>::max();
    side = std::isfinite(total)
        ? static_cast<float>(std::clamp(total, allow_signed ? -max : 0.0, max)) : 0;
  };
  apply(used.top, css.top, basis.height);
  apply(used.right, css.right, basis.width);
  apply(used.bottom, css.bottom, basis.height);
  apply(used.left, css.left, basis.width);
}

// resolve_stack_box counts padding but treats borders as paint-only.
// Account for CSS Grid borders in its layout input, not in the Style
// used by paint or exposed as the item's CSS padding.
EdgeSizes layout_insets(const Element& element, const Style& style) {
  auto p = style.padding;
  const auto* grid = dynamic_cast<const GridElement*>(&element);
  const auto* t = grid ? &grid->grid_template() : nullptr;
  if ((t && (t->automatic_minimum || t->subgrid_columns || t->subgrid_rows)) || FlexBox::used(&element)) {
    p.top += style.border_width.top;
    p.right += style.border_width.right;
    p.bottom += style.border_width.bottom;
    p.left += style.border_width.left;
  }
  return p;
}

// Keep the specified StyleState immutable. Each intrinsic probe starts
// afresh, including when the same grid is laid out at a different width.
void Layout::resolve_item_edges(const Element& e, float basis, bool css) {
  const auto* box = dynamic_cast<const StyledElement*>(unwrap(&e));
  if (!box) return FlexBox::resolve(e, basis, css);
  auto& used = box->grid_box_;
  const auto& p = e.grid_placement();
  // Every CSS Grid probe must see inline sizing mutations, including
  // the transition back to the base size when an overlay is cleared.
  const auto& o = box->inline_style();
  const bool resized = css && (o.preferred_size || o.min_size || o.max_size || o.padding || o.margin ||
                               o.percentage_size.width || o.percentage_size.height);
  const auto& m = box->style_state().base.margin;
  const bool margin = css && (m.left || m.right || m.top || m.bottom);
  if (!margin && !resized && !o.transform && !declared(p.margin) && !declared(p.padding)) {
    used.reset();
    return;
  }
  if (!used) used = std::make_unique<Style>();
  *used = apply_style_overlay(box->style_state().base, o);
  resolve_edges(used->margin, p.margin, {basis, basis}, true);
  if (declared(p.margin)) project_fieldset_edges(e, used->margin, p.margin);
  resolve_edges(used->padding, p.padding, {basis, basis}, false);
}
} // namespace cgpui::grid_detail
