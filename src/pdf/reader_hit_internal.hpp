#pragma once

#include "cgpui/core/geometry.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace cgpui::pdf::detail {

struct PageTarget {
  std::uint32_t page = 0;
  Point at{}; // normalized, before user rotation
  Rect visible{{}, {1, 1}}; // portion of paper visible at the time of this endpoint
  Size extent{1, 1}; // unrotated logical dimensions for distance comparisons
};

// Store only the rectangles that actually made the paint list. Adjacent
// pages in the same frame need not have the same orientation or aspect.
struct PaintedPages {
  struct Page { std::uint32_t page; Rect bounds; };
  std::array<Page, 3> drawn;
  std::size_t count = 0;
  std::optional<PageTarget> hit(Point p, Rect viewport, int rotation, bool clamp) const;
};

} // namespace cgpui::pdf::detail
