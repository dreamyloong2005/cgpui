#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/ui/grid_placement.hpp"
#include "cgpui/ui/style_box.hpp"

namespace cgpui {

// For ordinary block hosts outside Grid, resolve declared physical margin
// and padding lengths against the containing block's inline size. Its
// writing mode, not the Grid's, selects that axis. Supply a definite
// containing content box and the original (not previously used) style.
[[nodiscard]] Result<Style> grid_container_edges(
    Style original, const GridPlacement& edges, Size containing_block, GridWritingMode containing_mode);

} // namespace cgpui
