#pragma once

#include "grid_wpt_style.hpp"

namespace grid_wpt {

// A zero-content inline wrapper contributes no line. Retain both kinds
// of static wrapper as bare boxes so descendant order stays observable.
template <class Next>
cgpui::AnyElement relative_item(const Box& box, Next next) {
  using namespace cgpui;
  const auto count = box.get("child_count");
  const bool wrapper = box.get("static_wrapper");
  if (count < 1 || count > 16 || (wrapper && count != 1) ||
      (box.get("inline_wrapper") && !wrapper) || box.get("absolute") || box.get("fixed"))
    throw std::runtime_error("invalid relative Grid positioning tree");
  auto host = std::make_unique<StyledElement>(style_for(box));
  for (int i = 0; i < count; ++i) {
    auto child = next();
    const auto* block = dynamic_cast<const StyledElement*>(child.get());
    const auto position = child->position();
    if (!block || (position == Position::relative) == block->children().empty() ||
        (position == Position::fixed) != child->grid_placement().external_containing_block.has_value())
      throw std::runtime_error("unexpected positioned descendant of relative Grid item");
    host->children().push_back(std::move(child));
  }
  return host;
}

} // namespace grid_wpt
