#pragma once

#include "element_grid_position_internal.hpp"

namespace cgpui { class GridElement; struct GridTemplate; }

namespace cgpui::grid_detail {
[[nodiscard]] Rect static_grid_area(const GridElement& grid);
[[nodiscard]] GridAlign static_alignment(const GridTemplate& grid, const Element& child, bool columns);
void fit_static_grid(Size& room, const GridTemplate& grid, GridEdgeFlags insets,
                     GridAlign x, GridAlign y, Rect area, Rect block);
[[nodiscard]] Point static_grid_origin(const GridElement& grid, const Element& child, Size size,
                                       Point offset, Edges x, Edges y);
} // namespace cgpui::grid_detail
