#pragma once

#include "cgpui/ui/grid_lanes.hpp"
#include "cgpui/ui/style_values.hpp"

namespace cgpui {

class Element;

// Physical rectangles are relative to the content box. Supply the
// template which produced the snapshot and measured outer sizes (auto
// margins counted as zero). Includes relative offsets in placement.inset.
[[nodiscard]] Result<Rect> grid_lane_margin_box(const GridTemplate& grid,
    const GridLaneLayout& layout, std::size_t index, const GridPlacement& placement, Size outer);

// Lay out a premeasured, in-flow lane item in its used margin box.
// CSS percentages on margins and padding use the containing inline size.
// Coordinates are relative to the lane container's content origin.
[[nodiscard]] Result<Rect> place_grid_lane_item(const GridTemplate& grid,
    const GridLaneLayout& layout, std::size_t index, Element& item, Size outer, Point offset = {});

// Containing block for a grid-aligned out-of-flow descendant. Auto
// edges use the padding edge, not the end of the stacking range.
[[nodiscard]] Result<Rect> grid_lane_containing_block(const GridTemplate& grid,
    const GridLaneLayout& layout, const GridPlacement& placement, EdgeSizes padding = {});

// Post-layout absolute/fixed positioning of a measured lane descendant.
// offset is the content origin in the grid's margin box; a supplied
// static_position is the hypothetical margin origin in that same space.
// Fixed descendants require a host-supplied external containing block.
[[nodiscard]] Result<Rect> place_grid_lane_absolute(const GridTemplate& grid,
    const GridLaneLayout& layout, Element& item, EdgeSizes padding = {}, Point offset = {},
    std::optional<Point> static_position = {});

// Include the aligned range, tracks, end padding and actual in-flow
// margin boxes. Pass additional overflow (e.g. transformed border boxes)
// separately; it need not be followed by end padding.
[[nodiscard]] Size grid_lane_scroll_size(const GridTemplate& grid,
    const GridLaneLayout& layout, EdgeSizes padding, std::span<const Rect> margins,
    std::span<const Rect> extra = {});

} // namespace cgpui
