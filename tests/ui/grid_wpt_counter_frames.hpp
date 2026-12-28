#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"

#include <iomanip>
#include <limits>

namespace grid_wpt {

// In-flow block siblings, with numbered items and a probe in each.
// Paint in one pass: ink from a short row may overlap the next frame.
inline std::string counter_frames(const Request& r) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() < 3)
    throw std::runtime_error("incomplete numbered grids");
  std::ostringstream sizes, getters;
  sizes << std::setprecision(std::numeric_limits<float>::max_digits10);
  const auto inspect = [&](auto&& self, const GridLayout& layout) -> void {
    for (const auto& child : layout.subgrids) {
      getters << encode(child.columns.resolved_css()) << ' ';
      self(self, child);
    }
  };
  PaintList list;
  Images images;
  float y = 0;
  for (std::size_t i = 1; i < r.boxes.size();) {
    const auto& frame = r.boxes.at(i);
    auto element = build_item(r, i, images);
    auto& root = dynamic_cast<GridElement&>(*element);
    LayoutInput input;
    input.constraints.max_size.width = frame.get("available_width", input.constraints.max_size.width);
    auto layout = root.layout_grid(input);
    root.offset_layout({0, y});
    const auto size = layout.box.size;
    if (!(size.width > 0 && size.height > 0) || !std::isfinite(size.width + size.height))
      throw std::runtime_error("invalid block grid frame");
    sizes << size.width << ' ' << size.height << ' ';
    y += size.height;
    if (r.boxes.front().get("read_columns")) inspect(inspect, layout);
    root.paint(list);
  }
  return sizes.str() + ":" + getters.str() + ":" + paint_commands(list, images);
}

} // namespace grid_wpt
