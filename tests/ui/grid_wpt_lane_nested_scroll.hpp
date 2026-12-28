#pragma once

#include "grid_wpt_lane_scroll.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/grid_subgrid_scroll.hpp"

namespace grid_wpt {

inline std::string lane_nested_scroll(const Request& r) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 7)
    throw std::runtime_error("expected a nested subgrid frame");
  lane_scroll_detail::Tree tree(r);
  auto& middle = *tree.grids[2];
  const auto bar = r.boxes.front().values.at("scrollbar_height");
  if (!(bar > 0)) throw std::runtime_error("missing native scrollbar height");
  float used;
  if (r.boxes.front().get("forced_scroll")) {
    // A forced scrollbar on an ordinary subgrid participates in edge
    // projection from the outset, independently of the lane overflow pass.
    const auto port = checked(reserve_subgrid_scrollbars(middle.grid_template(),
        style_for(r.boxes[2]), {GridOverflow::scroll, GridOverflow::hidden, {bar, bar}}, false));
    middle.set_inline_style({.padding = port.style.padding});
    (void)tree.root.layout_grid({});
    used = port.reserved.bottom;
  } else {
    used = lane_scroll_detail::flush(tree, bar);
  }

  // Compare the full unclipped paint as well as the clip, scrollbar and
  // scroll extent. The sole unpadded content box must contain every child.
  const auto border = middle.resolved_style({}, {}).border_width;
  const auto [p, size] = middle.layout_bounds().value();
  const auto [start, extent] = tree.grids[3]->layout_bounds().value();
  if (start.x != p.x + border.left || start.y != p.y + border.top)
    throw std::runtime_error("unexpected scroll origin");
  for (int i = 0; i < 3; ++i) {
    const auto [q, s] = tree.leaf(i).layout_bounds().value();
    if (q.x < start.x || q.y < start.y || q.x + s.width > start.x + extent.width ||
        q.y + s.height > start.y + extent.height)
      throw std::runtime_error("unexpected overflow beyond the inner subgrid");
  }
  std::ostringstream out;
  out << std::setprecision(9) << used << ' ' << start.x << ' ' << start.y << ' '
      << size.width - border.left - border.right << ' '
      << size.height - border.top - border.bottom - used << ' '
      << extent.width << ' ' << extent.height << " : " << paint(tree.root);
  return out.str();
}

} // namespace grid_wpt
