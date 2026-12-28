#pragma once

#include "grid_wpt_paint.hpp"
#include "grid_wpt_style.hpp"
#include "grid_wpt_lane_position.hpp"

namespace grid_wpt {

// Outlines never enter sizing constraints. Paint one-pixel solid strips
// from each native post-layout border box, retaining overlap order.
inline void outline(cgpui::PaintList& list, const cgpui::Element& node, const Box& spec) {
  auto [p, s] = node.layout_bounds().value();
  const auto color = box_color(spec, "outline_");
  const float d = spec.get("outline_offset");
  p.x -= d;
  p.y -= d;
  s.width += 2*d;
  s.height += 2*d;
  if (!spec.values.contains("outline_r") || (d != -1 && d != 0) || s.width <= 0 || s.height <= 0)
    throw std::runtime_error("invalid native outline box");
  list.fill_rect({{p.x - 1, p.y - 1}, {s.width + 2, 1}}, color);
  list.fill_rect({{p.x + s.width, p.y}, {1, s.height}}, color);
  list.fill_rect({{p.x - 1, p.y + s.height}, {s.width + 2, 1}}, color);
  list.fill_rect({{p.x - 1, p.y}, {1, s.height}}, color);
}

inline std::string outline_matrix(const Request& r, const cgpui::GridElement& root) {
  if (root.children().empty() || r.boxes.size() != 1 + 3*root.children().size())
    throw std::runtime_error("missing matrix descendants");
  cgpui::PaintList list;
  root.paint(list);
  std::size_t i = 1;
  for (const auto& child : root.children()) {
    const auto& grid = dynamic_cast<const cgpui::GridElement&>(*child);
    const auto& nested = dynamic_cast<const cgpui::GridElement&>(*grid.children().at(0));
    if (grid.children().size() != 1 || nested.children().size() != 1)
      throw std::runtime_error("unexpected matrix structure");
    outline(list, grid, r.boxes[i]);
    outline(list, nested, r.boxes[i+1]);
    i += 3;
  }
  return lane_position_bounds(root) + " | " + paint_commands(list, {});
}

} // namespace grid_wpt
