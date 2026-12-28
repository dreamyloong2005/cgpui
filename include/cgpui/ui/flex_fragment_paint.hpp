#pragma once

#include "cgpui/ui/flex_fragment_flow.hpp"

namespace cgpui {

class PaintList;

// Paint one zero-based page of the current CSS layout. The sheet is the
// physical content area; its block size is the full fragmentainer extent.
// first_extent is the space left at block-end on page 0. The root's low
// physical inline edge maps to the sheet's; visible inline overflow is
// clipped only at the sheet edge. The original layout is not translated.
[[nodiscard]] Result<void> paint_flex_fragment(
    const FlexElement& root, PaintList& list, Rect sheet,
    float first_extent, std::size_t page_index,
    GridFragmentainer host = GridFragmentainer::page);

} // namespace cgpui
