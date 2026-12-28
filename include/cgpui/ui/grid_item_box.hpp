#pragma once

#include "cgpui/ui/grid_calculation.hpp"
#include <optional>

namespace cgpui {

struct GridEdgeFlags {
  bool left = false;
  bool right = false;
  bool top = false;
  bool bottom = false;
};
using GridAutoMargins = GridEdgeFlags;

// Margin and padding percentages reference the inline size of the
// grid area (Grid §6.4); inset percentages use their own physical axis.
struct GridEdgeLength {
  float pixels = 0;
  float percent = 0;
  GridCalculation calculation; // Replaces both linear terms when present.
};

struct GridEdgeSizes {
  std::optional<GridEdgeLength> top, right, bottom, left;
};

// Preferred content-box ratio. Either component may be zero, in which
// case the ratio is degenerate and does not influence sizing.
struct GridAspectRatio {
  float width = 1;
  float height = 1;
  bool prefer_natural = false; // "auto <ratio>" on replaced elements.
};

// A zero Style size normally means "unspecified". Keep authored zero
// dimensions distinct in CSS grid layout without changing other containers.
struct GridAuthoredZeros {
  bool width = false;
  bool height = false;
  bool min_width = false;
  bool min_height = false;
};

} // namespace cgpui
