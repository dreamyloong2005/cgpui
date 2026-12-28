#pragma once

#include "cgpui/ui/grid_scrollport.hpp"
#include "cgpui/ui/style_box.hpp"

namespace cgpui {

// Non-overlay scrollbar space inside a subgrid participates in edge
// projection to the parent tracks. The adjusted style is for layout;
// preserve the original declarations when computing a subsequent pass.
struct GridSubgridScroll {
  Style style;
  EdgeSizes reserved;
  bool horizontal = false;
  bool vertical = false;
};

// Pass the previous overflow state for auto axes. Forced bars always
// reserve space; stable additionally reserves the logical inline gutter
// on scroll containers, including overflow:hidden. Supply resolved
// physical sizes and apply clipping at the resulting client rectangle.
[[nodiscard]] Result<GridSubgridScroll> reserve_subgrid_scrollbars(
    const GridTemplate& grid, Style box, GridScrollbarOptions options,
    bool stable, bool overflow_x = false, bool overflow_y = false);

} // namespace cgpui
