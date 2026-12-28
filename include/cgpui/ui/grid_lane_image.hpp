#pragma once

#include "cgpui/renderer/renderer_types.hpp"
#include "cgpui/ui/grid_lane_item.hpp"

namespace cgpui {

struct GridLaneImage {
  GridPlacement placement;
  ImageAssetDescriptor asset;
};

// Undecorated replaced items with one automatic size and a percentage
// (or grid-axis stretch) on the other axis, optionally capped in pixels.
// A stacking-axis percentage requires a definite stacking_extent and feeds
// intrinsic track sizing. A grid-axis percentage resolves after placement.
[[nodiscard]] Result<GridLaneBoxLayout> layout_grid_lane_images(
    const GridTemplate& grid, std::span<const GridLaneImage> images, GridLaneOptions options);

} // namespace cgpui
