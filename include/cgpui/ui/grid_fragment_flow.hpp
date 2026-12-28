#pragma once

#include "cgpui/ui/grid_fragment_context.hpp"
#include "cgpui/ui/grid_fragment_fill.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace cgpui {

class GridElement;

// From the root, follow child_index and then each descendant index.
// Paint just that subtree within clip (in continuous root coordinates),
// translating the clip's block-start to offset from the indicated page's
// block-start. A forced_after here never forces a neighboring item to split.
struct GridItemSlice {
  std::size_t child_index, page_index;
  Rect clip;
  float offset;
  bool forced_after;
  std::vector<std::size_t> descendants;
  std::optional<Rect> decoration_box; // Joined border box in source coordinates, not a child clip.
};

struct GridFragmentFlow {
  GridLayout continuous;
  std::vector<GridItemSlice> slices;
  // Measured from the first available position, including fragmentation space.
  double content_extent = 0;
  double overflow_extent = 0; // Limited by clip_extent, unlike content_extent.
  std::size_t page_count = 0;
  std::vector<GridFragmentFill> background_fills;
  double decoration_start = 0, decoration_end = 0; // Root border interval from page zero.
};

// Parallel flows for direct Grid children, including absolute items,
// horizontal blocks and atomic lines. Nested Grids need matching progression
// and undecorated block edges. The host paints intermediate Grid decorations.
// See grid-layout.md for positioned boxes and background_fills limits.
// Does not paginate text or lay out a new DOM. Invalid geometry is rejected.
[[nodiscard]] Result<GridFragmentFlow> layout_grid_fragment_flow(
    const GridElement& root, LayoutInput input, GridFragmentContext context);

} // namespace cgpui
