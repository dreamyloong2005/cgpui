#pragma once

#include "cgpui/core/geometry.hpp"

#include <cmath>

namespace grid_wpt {

// A percentage image inside a scrolling box may carry an active clip
// without losing any pixels. Partial and nonuniform image clips remain
// unsupported; do not replace them by an unclipped image.
inline bool contained_image(cgpui::Rect image, cgpui::Rect clip) {
  for (const auto& [p, s] : {image, clip}) {
    if (!(s.width >= 0 && s.height >= 0) || !std::isfinite(p.x + s.width) ||
        !std::isfinite(p.y + s.height)) return false;
  }
  return image.origin.x >= clip.origin.x && image.origin.y >= clip.origin.y &&
         image.origin.x + image.size.width <= clip.origin.x + clip.size.width &&
         image.origin.y + image.size.height <= clip.origin.y + clip.size.height;
}

} // namespace grid_wpt
