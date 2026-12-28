#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/core/geometry.hpp"

#include "cgpui/ui/flex_breaks.hpp"

#include <span>
#include <vector>

namespace cgpui {

class FlexElement;

struct FlexFragment {
  Rect clip; // Physical clip in the coordinate space of the laid-out element.
  float block_offset = 0;
  float remaining = 0;
  bool forced_after = false;
};

// Slice a continuous layout, including in-flow descendants visibly extending
// beyond the block end, into pages or equal columns. Supply the points from
// FlexElement::fragment_breaks() or explicit cuts for a custom flow.
// For parallel columns use flex_fragment_flow() in flex_fragment_flow.hpp.
// An empty leading clip defers the container when no item fits on a
// partially filled first page. Subsequent clips always advance.
[[nodiscard]] Result<std::vector<FlexFragment>> flex_fragments(
    const FlexElement& root, float extent, float first_extent,
    std::span<const FlexBreakpoint> opportunities = {});

} // namespace cgpui
