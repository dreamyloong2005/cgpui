#pragma once

#include "grid_wpt_lane_flow.hpp"
#include "grid_wpt_frame.hpp"
#include <algorithm>

namespace grid_wpt {

// Reuse all the same objects, but remeasure both axes and reselect the
// lane for every child after changing the template or the box tree.
inline std::string lane_edit(const Request& r, const std::string& css,
    cgpui::AnyElement (*build)(const Request&, std::size_t&, Images&)) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  if (r.kind != "reftest" || r.boxes.size() < 3 || r.boxes.size() > 129)
    throw std::runtime_error("invalid editable lanes");
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(b)});
  configure(root, b, {});
  Images images;
  auto& nodes = root.children();
  std::vector<Box> leaves;
  for (std::size_t i = 1; i < r.boxes.size();) {
    leaves.push_back(r.boxes[i]);
    nodes.push_back(build(r, i, images));
    if (i != leaves.size()+1) throw std::runtime_error("expected direct lane leaves");
  }
  const auto flush = [&](bool rows) {
    const auto& s = root.style();
    const auto& edge = s.border_width;
    const auto axis = rows ? "height" : "width", stack = rows ? "width" : "height";
    GridLaneOptions options{!rows, b.get(axis), r.context.em};
    options.intrinsic = !b.values.contains(axis);
    if (b.values.contains(stack)) options.stacking_extent = b.get(stack);
    const auto layout = measured_lane_flow(root, r, leaves, options);
    if (layout.columns == rows || layout.areas.size() != nodes.size())
      throw std::runtime_error("stale lane orientation or placement");
    const auto cross = b.get(stack, layout.stacking_size);
    Size size = rows ? Size{cross, layout.grid_size} : Size{layout.grid_size, cross};
    size.width += lane_dx(b) + edge.left + edge.right;
    size.height += lane_dy(b) + edge.top + edge.bottom;
    root.place_layout({{}, size});
    for (auto& node : nodes)
      node->offset_layout({edge.left+s.padding.left, edge.top+s.padding.top});
    return paint(root, images);
  };
  const bool rows = b.get("lane_rows") != 0;
  const auto before = flush(rows);
  if (r.to == "insert-before") {
    auto from = b.get("move_child", -1), to = b.get("before_child", -1);
    if (!(to >= 0 && to < from && from < leaves.size() &&
          to == std::floor(to) && from == std::floor(from)))
      throw std::runtime_error("invalid reorder operation");
    const auto move = [&](auto& v) {
      auto start = v.begin()+static_cast<std::ptrdiff_t>(to);
      auto end = v.begin()+static_cast<std::ptrdiff_t>(from);
      std::rotate(start, end, end+1);
    };
    move(nodes);
    move(leaves);
  } else {
    if (r.to != "grid-lanes-direction:row" && r.to != "grid-lanes-pack:dense" && r.to != "fit-tolerance:infinite")
      throw std::runtime_error("unknown lane mutation");
    root.set_grid_template(checked(parse_grid_template(css+";"+r.to, r.context)));
  }
  auto after = flush(rows || r.to == "grid-lanes-direction:row");
  if (before.empty() || before == after) throw std::runtime_error("no visible lane reflow");
  return after;
}

} // namespace grid_wpt
