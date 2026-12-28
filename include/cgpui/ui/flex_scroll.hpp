#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/core/geometry.hpp"

namespace cgpui {

class Element;

struct FlexScrollMetrics {
  Size client; // Physical padding box excluding non-overlay scrollbar gutters.
  Size scroll; // Reachable content extent, including the end padding.
  Point min_offset;
  Point max_offset;
};

// Inspect a laid-out CSS Flex container or one of its normal-flow blocks.
// Positions are window coordinates, so translating a tree preserves its range.
// No relayout, thumb placement, scroll translation or clipping is performed.
[[nodiscard]] Result<FlexScrollMetrics> flex_scroll_metrics(const Element& root);

} // namespace cgpui
