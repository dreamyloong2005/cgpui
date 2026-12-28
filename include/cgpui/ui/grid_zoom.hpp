#pragma once

#include "cgpui/ui/grid_layout.hpp"

namespace cgpui {

// CSS Viewport §4: scale absolute terms, not percentage coefficients
// or fractions. Hosts must scale their own content and constraints too.
[[nodiscard]] Result<GridTemplate> zoom_grid_template(GridTemplate grid, float factor);
[[nodiscard]] Result<std::string> unzoom_grid_tracks(const GridUsedTracks& tracks, float factor);

} // namespace cgpui
