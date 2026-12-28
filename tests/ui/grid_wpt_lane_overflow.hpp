#pragma once

#include "grid_wpt_lane_line.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/grid_scrollport.hpp"
#include "cgpui/ui/element_grid.hpp"

namespace grid_wpt {

// Compare the complete translated child paint before clipping, together
// with the native clip and scrollbar rectangles. The stationary frame's
// colors, border and external flow are independently paired by the runner.
inline std::string lane_overflow(const Request& r, const std::string& source) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() < 2) throw std::runtime_error("empty overflow frame");
  const auto& b = r.boxes.front();
  GridElement root(checked(parse_grid_template(source, r.context)), {.base=style_for(b)});
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    const auto& child = r.boxes[i];
    if (!child.get("width") || !child.get("height") || !child.values.contains("fill_r"))
      throw std::runtime_error("expected a fixed painted child");
    auto e = std::make_unique<LaneLine>(child);
    configure(*e, child, checked(parse_grid_placement(child.css, r.context)));
    root.children().push_back(std::move(e));
  }
  GridScrollport port;
  if (b.get("visible")) {
    port.layout = root.layout_grid({});
    port.client.size = port.frame = port.layout.box.size;
  } else {
    const auto mode = [](float v) {
      if (v == 0) return GridOverflow::automatic;
      if (v == 1) return GridOverflow::scroll;
      if (v == 2) return GridOverflow::hidden;
      throw std::runtime_error("unknown overflow mode");
    };
    port = checked(layout_grid_scrollport(root,
        {mode(b.values.at("overflow_x")), mode(b.values.at("overflow_y")),
         {b.get("bar_width"), b.get("bar_height")}, {b.get("scroll_left"), b.get("scroll_top")}}));
  }
  const auto& [p, extent] = port.client;
  PaintList list;
  for (const auto& child : root.children()) {
    child->offset_layout({p.x-port.offset.x, p.y-port.offset.y});
    child->paint(list);
  }
  std::ostringstream out;
  out << std::setprecision(9)
      << port.frame.width << ' ' << port.frame.height << ' ' << p.x << ' ' << p.y << ' '
      << extent.width << ' ' << extent.height << ' ' << port.horizontal << ' ' << port.vertical << ' '
      << port.layout.scroll_size.width << ' ' << port.layout.scroll_size.height << ' '
      << port.origin.x+port.offset.x << ' ' << port.origin.y+port.offset.y
      << " : " << paint_commands(list, {});
  return out.str();
}

} // namespace grid_wpt
