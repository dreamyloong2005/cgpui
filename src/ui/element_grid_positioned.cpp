#include "element_grid_layout_internal.hpp"
#include "element_grid_static_block_internal.hpp"

#include "cgpui/ui/grid_positioning_host.hpp"
#include "element_grid_lane_absolute_internal.hpp"

bool cgpui::GridPositioningHost::grid_static_from_right(const Element&) const { return false; }

namespace cgpui::grid_detail {

// Resolve out-of-flow descendants only after item sizes and baselines are
// final. Their grid lines must neither grow tracks nor occupy cells.
void Layout::position_out_of_flow(const GridLaneLayout* lanes) {
  const auto positioned = [&](Element& item, std::optional<Point> anchor = {}) {
    return lanes && place_lane_absolute(t_, *lanes, item, root_.style().padding,
                                         box_.content_offset, anchor, input_).has_value();
  };
  for (const auto& child : root_.children()) {
    if (!child) continue;
    if (child->position() != Position::relative) {
      if (!positioned(*child)) position_absolute(*child, {});
      continue;
    }
    const auto* item = unwrap(child.get());
    const auto* box = dynamic_cast<const StyledElement*>(item);
    if (!box || !box->layout_bounds()) continue;
    const auto* host = dynamic_cast<const GridPositioningHost*>(item);
    if (!host) {
      if (!lanes || child->grid_placement().relative_container) position_in_item(*box);
      continue;
    }
    const auto origin = box->layout_bounds()->origin;
    for (const auto& descendant : box->children()) {
      if (!descendant || descendant->position() != Position::absolute) continue;
      // Hosts own the static anchor, not necessarily the percentage basis.
      // A nested Grid skips anchors it resolved in its own external frame.
      if (auto anchor = host->grid_static_position(*descendant)) {
        anchor->x += origin.x;
        anchor->y += origin.y;
        descendant->inherit_text_style(box->child_text_style());
        if (positioned(*descendant, anchor)) continue;
        position_absolute(*descendant, {anchor, host->grid_static_from_right(*descendant),
                                        dynamic_cast<const GridElement*>(item)});
      }
    }
  }
}

} // namespace cgpui::grid_detail
