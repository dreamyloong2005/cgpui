#pragma once

#include "grid_wpt_paint.hpp"
#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/element_grid.hpp"

#include <iomanip>
#include <limits>

namespace grid_wpt {

// A single in-flow subgrid. The lane host supplies its directly measured
// child snapshot; ordinary grids keep that snapshot in the parent result.
// The getter and paint MUST observe the same layout, even for orthogonal axes.
inline std::string track_frame(const Request& r, const cgpui::GridElement& root,
                               const Images& images, const cgpui::GridLayout& layout,
                               const cgpui::GridUsedTracks* lane_axis = nullptr) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const bool nested = b.get("read_nested"), rows = b.get("read_rows");
  if (root.children().size() != 1 || (!lane_axis && layout.subgrids.size() != 1) ||
      (lane_axis && !nested && rows != bool(b.get("lane_rows"))))
    throw std::runtime_error("unexpected track frame getter");
  const auto& child = dynamic_cast<const GridElement&>(*root.children().front());
  const auto& target = nested && !lane_axis ? layout.subgrids.front() : layout;
  const auto& tracks = !nested && lane_axis ? *lane_axis : rows ? target.rows : target.columns;
  const auto [origin, size] = root.layout_bounds().value();
  if (origin.x || origin.y) throw std::runtime_error("offset track frame");
  float baseline = root.block_baseline().value_or(size.height);
  if (lane_axis) {
    // With only one horizontal, marginless in-flow item, export its
    // baseline at the actual stacked position (including border/padding).
    const auto box = child.layout_bounds().value();
    baseline = box.origin.y + child.block_baseline().value_or(box.size.height);
  }
  std::string encoded = encode(tracks.resolved_css());
  if (b.get("read_chain")) {
    if (lane_axis || !nested || !b.get("lane_tree")) throw std::runtime_error("invalid chained getter");
    // Every descendant in the direct subgrid chain is a CSSOM target.
    // Read the layout that supplied paint, never a new standalone layout.
    for (auto* box = &target; !box->subgrids.empty();) {
      if (box->subgrids.size() != 1) throw std::runtime_error("branched track getter");
      box = &box->subgrids.front();
      encoded += "/" + encode((rows ? box->rows : box->columns).resolved_css());
    }
  }
  std::ostringstream out;
  out << std::setprecision(std::numeric_limits<float>::max_digits10)
      << size.width << ' ' << size.height << ' ' << baseline << ':'
      << encoded << ':' << paint(root, images, &b);
  return out.str();
}

} // namespace grid_wpt
