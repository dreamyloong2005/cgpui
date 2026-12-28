#pragma once

#include "cgpui/core/geometry.hpp"

#include <span>

namespace cgpui {

// One continuous, top-left-oriented desktop space. A logical client pixel may
// span a different number of desktop units on each output.
struct DockDisplay {
  Rect work;
  float units_per_pixel = 1;
  float backing_scale = 1; // May change without changing the desktop space.
};

struct DockClient {
  Point origin;
  float units_per_pixel = 1;
  [[nodiscard]] Point to_desktop(Point client) const;
  [[nodiscard]] Point from_desktop(Point desktop) const;
};

// Window origin is the outer frame's desktop position; size is the logical
// client size. Decoration extents are in logical client pixels.
[[nodiscard]] Rect constrain_dock_frame(Rect bounds, Size decoration,
                                        std::span<const DockDisplay> displays);

} // namespace cgpui
