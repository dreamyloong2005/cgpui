#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/core/geometry.hpp"

namespace grid_wpt {

// Only for the flex and multicolumn reference hosts. Perform line
// alignment and column balancing in inline/block coordinates, then
// translate every fragment back to the physical paint coordinate system.
struct BaselineAxis {
  bool vertical, rl, rtl;
  explicit BaselineAxis(const Box& frame)
      : vertical(frame.get("host_vertical") != 0), rl(frame.get("host_rl") != 0),
        rtl(frame.get("host_rtl") != 0) {}

  cgpui::Size swap(cgpui::Size size) const {
    return vertical ? cgpui::Size{size.height, size.width} : size;
  }
  float distance(float at, float block) const { return rl ? block - at : at; }
  cgpui::Point physical(cgpui::Point origin, cgpui::Size item, cgpui::Size extent) const {
    if (rtl) origin.x = extent.width - origin.x - item.width;
    if (rl) origin.y = extent.height - origin.y - item.height;
    return vertical ? cgpui::Point{origin.y, origin.x} : origin;
  }
};

} // namespace grid_wpt
