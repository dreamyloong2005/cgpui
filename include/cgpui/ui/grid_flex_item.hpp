#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/ui/grid_placement.hpp"

namespace cgpui {

enum class GridFlexAxis { width, height };

// Flexbox §4.5, §9.2: the hypothetical main content size of a non-replaced
// Grid or Grid Lanes container participating as a flex item. Supply a definite
// content-box basis, the measured main-axis min-content size, resolved pixel
// limits and computed scrollability per physical axis. The preferred cross
// size (if definite) is used for aspect-ratio transfer. This is before any
// free-space distribution by the flex container.
[[nodiscard]] Result<float> grid_flex_hypothetical_size(
    const GridPlacement& item, GridFlexAxis axis, float basis, float min_content);

} // namespace cgpui
