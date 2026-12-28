#pragma once

#include "cgpui/ui/element_grid.hpp"
#include "grid_wpt_protocol.hpp"

namespace grid_wpt {

// The edited block is ordinary in-flow content, not a second subgrid
// item. Flush the live tree before mutating that same descendant.
inline void edit_block(cgpui::GridElement& root, const Request& r, cgpui::LayoutInput input) {
  using namespace cgpui;
  auto* grid = dynamic_cast<GridElement*>(root.child());
  auto* block = grid ? dynamic_cast<StyledElement*>(grid->child()) : nullptr;
  const float height = r.boxes.front().get("edited_height");
  if (r.kind != "reftest" || r.boxes.size() != 3 || !block || !block->children().empty() ||
      dynamic_cast<GridElement*>(block) || height <= 0)
    throw std::runtime_error("invalid nested block height edit");
  auto inner = std::make_unique<StyledElement>(Style{});
  auto& target = *inner;
  block->children().push_back(std::move(inner));
  (void)root.layout_grid(input);
  if (!target.layout_bounds() || target.layout_bounds()->size.height != 0)
    throw std::runtime_error("expected an empty block before height edit");
  target.set_inline_style({.preferred_size=Size{0, height}});
}

} // namespace grid_wpt
