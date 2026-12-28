#pragma once

#include "cgpui/ui/grid_fragment_flow.hpp"

namespace cgpui {

class PaintList;

// Paint just the root box, joined across pages and clipped to this page.
// Use the flow's original context. Translate its logical page start
// (page_index * page_extent along the fragmentation axis) in the host.
[[nodiscard]] Result<void> paint_grid_fragment_background(
    const GridElement& root, const GridFragmentFlow& flow, GridFragmentContext context,
    std::size_t page_index, PaintList& list);

// Paint one source clip from the current continuous layout. The host
// applies the page translation, stacking order and background fills.
// Separately positioned descendants are excluded from their wrapper.
[[nodiscard]] Result<void> paint_grid_fragment_slice(
    const GridElement& root, const GridItemSlice& slice, PaintList& list);

} // namespace cgpui
