#include "layout_smoke.hpp"

#include "cgpui/prelude.hpp"

#include <algorithm>
#include <iostream>

namespace inspector {
using namespace cgpui;
namespace {
bool geometry(const FrameSample& frame, bool rtl) {
  if (frame.grid_samples_incomplete || frame.grids.size() != 2) return false;
  const auto& outer = frame.grids[0];
  const auto& nested = frame.grids[1];
  const auto named = [](const GridAxisSample& axis, std::size_t i, std::string_view label) {
    return i < axis.names.size() && std::ranges::find(axis.names[i], label) != axis.names[i].end();
  };
  return outer.node < frame.nodes.size() && nested.node < frame.nodes.size() &&
      frame.nodes[outer.node].key == "grid" && frame.nodes[nested.node].key == "nested" &&
      frame.nodes[nested.node].parent == outer.node && !frame.nodes[nested.node].element_id &&
      !outer.columns.inherited && !outer.rows.inherited && nested.columns.inherited && nested.rows.inherited &&
      outer.columns.reversed == rtl && nested.columns.reversed == rtl && !nested.rows.reversed &&
      outer.columns.tracks.size() == 3 && outer.rows.tracks.size() == 2 &&
      nested.columns.tracks.size() == 2 && nested.rows.tracks.size() == 2 &&
      named(outer.columns, 0, "rail") && named(nested.columns, 0, "main") &&
      named(nested.columns, 0, "cards") && named(nested.rows, 1, "body") &&
      named(nested.rows, 1, "detail") && outer.columns.gap == 12 && outer.rows.gap == 8 &&
      outer.rows.tracks.front().separation_after > outer.rows.gap;
}
} // namespace

bool LayoutSmoke::grid(bool rtl) const {
  if (!geometry(frame, rtl)) {
    std::cerr << "Grid layout mismatch rtl=" << rtl << " grids=" << frame.grids.size() << '\n';
    return false;
  }
  const auto match = [&](Rect column, Rect row, Color color) {
    // Interior of a track intersection, below the label and clear of rounded edges.
    const Point point{column.origin.x + column.size.width * .5F, row.origin.y + row.size.height * .7F};
    return matches(point, color, "Grid pixel mismatch at ");
  };
  const auto& sub = frame.grids[1];
  return match(frame.grids[0].columns.tracks[0].bounds, sub.rows.tracks[1].bounds, rgb(49, 67, 104)) &&
      match(sub.columns.tracks[0].bounds, sub.rows.tracks[0].bounds, rgb(29, 105, 105)) &&
      match(sub.columns.tracks[1].bounds, sub.rows.tracks[1].bounds, rgb(82, 66, 128)) &&
      controls(frame.grids[0].node, sub.node, sub.content, "Column 2/2", "Row 1/2");
}
} // namespace inspector
