#pragma once

#include "element_grid_block_position_internal.hpp"
#include "element_grid_internal.hpp"

#include <span>
#include <vector>

namespace cgpui::grid_detail {

// Follow the same plain blocks as Layout::position_in_item. Stop at
// the first new containing block: its anchors travel with its paint.
// The callback sees the actual paint parent and a borrowed index path.
template<class Visit>
void visit_fragment_exports(const GridElement& grid, const StyledElement& item, Visit visit) {
  const auto& t = grid.grid_template();
  if (!t.automatic_minimum || t.writing_mode != GridWritingMode::horizontal_tb) return;
  std::vector<std::size_t> path;
  const auto walk = [&](auto&& self, const StyledElement& block, bool rtl) -> void {
    if (block.position() != Position::relative || !positionable_block(block) || establishes_block_cb(block))
      return;
    const auto& children = block.children();
    rtl = block.grid_placement().rtl.value_or(rtl);
    const Element* previous = nullptr;
    for (std::size_t i = 0; i < children.size(); ++i) {
      if (!children[i]) continue;
      const auto& child = *children[i];
      path.push_back(i);
      if (child.position() == Position::relative) {
        if (const auto* nested = dynamic_cast<const StyledElement*>(&child)) self(self, *nested, rtl);
        if (child.layout_bounds()) previous = &child;
      } else if (child.position() == Position::absolute && !child.grid_placement().external_containing_block) {
        visit(block, child, std::span<const std::size_t>(path), previous, rtl);
      }
      path.pop_back();
    }
  };
  walk(walk, item, t.used_rtl());
}

} // namespace cgpui::grid_detail
