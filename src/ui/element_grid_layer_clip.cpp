#include "element_grid_layer_index_internal.hpp"
#include "element_grid_overflow_policy_internal.hpp"
#include "cgpui/ui/element_style_nodes.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

LayerClips LayerClips::descend(const Element& child, bool anchor, std::optional<Rect> outer) const {
  if (child.position() == Position::relative) return *this;
  if (child.position() == Position::fixed || child.grid_placement().external_containing_block) return {};
  // A forwarded anchor bypasses this host, not the containing Grid's
  // own clip. The positioned child now establishes a new containing block.
  const auto inherited = anchor ? outer : containing;
  return {inherited, inherited};
}

void LayerClips::enter(const StyledElement& box, bool establishes) {
  if (const auto clip = overflow_clip(box)) {
    if (flow) {
      const auto [a, size] = *flow;
      const auto [b, other] = *clip;
      const float x = std::max(a.x, b.x), y = std::max(a.y, b.y);
      const float right = std::min(a.x + size.width, b.x + other.width);
      const float bottom = std::min(a.y + size.height, b.y + other.height);
      flow = Rect{{x, y}, {std::max(0.F, right - x), std::max(0.F, bottom - y)}};
    } else flow = clip;
  }
  if (establishes) containing = flow;
}

} // namespace cgpui::grid_detail
