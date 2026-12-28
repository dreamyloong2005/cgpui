#include "element_grid_block_position_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include "element_grid_static_block_internal.hpp"
#include "element_grid_visual_internal.hpp"

#include <typeinfo>

namespace cgpui::grid_detail {

bool positionable_block(const StyledElement& node) {
  // Custom widgets, nested Grids and transformed boxes own their coordinate
  // systems. Never take over a subclass's descendant layout.
  const auto& p = node.grid_placement();
  return typeid(node) == typeid(StyledElement) && node.layout_bounds() &&
      p.writing_mode.value_or(GridWritingMode::horizontal_tb) == GridWritingMode::horizontal_tb &&
      !node.inline_style().transform &&
      node.style().transform == AffineTransform::identity();
}

bool establishes_block_cb(const Element& block) {
  const auto& p = block.grid_placement();
  return p.relative_container || p.sticky.has_value();
}

// A static item supplies a hypothetical position but no new CB. Until
// we enter a positioned block, Grid §10.1 resolves the absolute's grid
// lines against the Grid, after its final tracks and item sizes are known.
void Layout::position_in_item(const StyledElement& item) {
  if (!t_.automatic_minimum || !horizontal_ || !positionable_block(item)) return;
  struct Flow {
    bool rtl, cb_rtl;
    std::optional<Rect> containing;
  };
  const auto visit = [&](auto&& self, const StyledElement& block, Flow flow) -> void {
    flow.rtl = block.grid_placement().rtl.value_or(flow.rtl);
    if (establishes_block_cb(block)) {
      flow.containing = padding_bounds(block, border_bounds(block, true));
      flow.cb_rtl = flow.rtl;
    }
    const auto& style = block.style();
    const Rect content = stack_box_content_rect(*block.layout_bounds(), style);
    Point anchor = content.origin;
    bool preceding = false;
    for (const auto& child : block.children()) {
      if (!child) continue;
      const auto& p = child->grid_placement();
      if (child->position() == Position::relative) {
        // A static block contributes its own hypothetical origin but not a
        // new containing block. Stop at nested independent layout contexts.
        const auto* nested = dynamic_cast<const StyledElement*>(unwrap(child.get()));
        if (nested && positionable_block(*nested)) self(self, *nested, flow);
        if (const auto& r = child->layout_bounds()) {
          anchor.y = r->origin.y + r->size.height;
          preceding = true;
        }
        continue;
      }
      // A viewport or other external frame must be supplied by the host.
      // Auto insets still use the hypothetical position in the static flow.
      if (child->position() == Position::fixed && !p.external_containing_block) continue;
      const Point origin{anchor.x, anchor.y + (preceding ? style.gap : 0)};
      const auto cb = p.external_containing_block ? p.external_containing_block : flow.containing;
      const bool cb_rtl = p.external_containing_block ? t_.used_rtl() : flow.cb_rtl;
      position_absolute(*child, {.point = origin, .block_width = content.size.width,
                                 .block_rtl = flow.rtl, .cb_rtl = cb_rtl}, cb);
    }
  };
  visit(visit, item, {t_.used_rtl(), t_.used_rtl(), {}});
}

} // namespace cgpui::grid_detail
