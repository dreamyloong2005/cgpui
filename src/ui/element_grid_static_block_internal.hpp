#pragma once

#include "element_grid_position_internal.hpp"

namespace cgpui { class GridElement; struct GridTemplate; }

namespace cgpui::grid_detail {

// Inline hosts provide a point. A block's static rectangle also has
// inline extent; a nested Grid supplies its entire content rectangle.
struct StaticAnchor {
  std::optional<Point> point;
  bool right = false;
  const GridElement* grid = nullptr;
  std::optional<float> block_width;
  bool block_rtl = false, cb_rtl = false;

  [[nodiscard]] GridAlign inset_alignment(GridAlign, const GridTemplate&, const struct SubjectStyle&, bool) const;
  [[nodiscard]] Rect block_rect() const;
  [[nodiscard]] Point block_origin(Size size, GridAlign x, GridAlign y, Point offset,
                                   Edges limit_x, Edges limit_y) const;
};

[[nodiscard]] const GridTemplate& static_block_style(bool rtl);

} // namespace cgpui::grid_detail
