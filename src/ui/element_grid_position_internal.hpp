#pragma once

#include "element_grid_internal.hpp"
#include <span>
namespace cgpui::grid_detail {

[[nodiscard]] Point sticky_origin(const Element& element, const GridStickyPosition& sticky,
                                 Rect box, Rect content, bool reverse_x, bool reverse_y);

struct Edges { float start, end; };
void extend_scroll_limit(Edges& limit, bool reverse);
[[nodiscard]] GridAlign positioned_fallback(GridAlign value);
struct PositionedLines { int from = -1, to = -1; };
PositionedLines positioned_lines(const GridAxisPlacement&, const std::string&, const AxisSpec&,
                                 int count, int before, std::span<const Sizing>);
[[nodiscard]] Edges positioned_edges(const GridAxisPlacement& p, const std::string& area,
    const AxisSpec& spec, std::span<const double> offsets, std::span<const float> sizes,
    int before, Edges padding, float scroll_extent = 0, std::span<const Sizing> sizing = {});

// Physical low/high edge flags. Only logical start/end alignment reverses.
struct PositionedAxis {
  bool low_set, high_set, reverse;
  bool auto_low, auto_high;
  bool inline_axis;
  [[nodiscard]] float position(GridAlign align, float origin, float available,
                               float size, Edges limit, bool unsafe = false) const;
};

} // namespace cgpui::grid_detail
