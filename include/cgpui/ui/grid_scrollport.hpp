#pragma once

#include "cgpui/ui/grid_layout.hpp"
#include "cgpui/ui/grid_overflow.hpp"

namespace cgpui {

class GridElement;

// Both options must be scrollable computed modes (auto, scroll, hidden).
struct GridScrollbarOptions {
  GridOverflow x = GridOverflow::automatic;
  GridOverflow y = GridOverflow::automatic;
  Size gutters; // vertical bar width, horizontal bar height; zero for overlays
  Point offset; // requested CSSOM scrollLeft and scrollTop in physical coordinates
};

struct GridScrollport {
  GridLayout layout; // final content, tracks and scroll extent in client coordinates
  Size frame; // physical padding box including reserved scrollbar space
  Rect client; // physical viewport inside the frame, including padding
  bool horizontal = false;
  bool vertical = false;
  Point offset; // clamped, negative on axes overflowing toward left or top
  Point origin; // distance from physical top-left at zero offset, for scrollbar thumbs
};

// CSS Overflow §4 for a standalone Grid. Set definite content sizes on
// the root Style, leaving an axis unspecified for intrinsic sizing. Supply
// physical outer constraints before reserving gutters. Resolve external
// percentages, min/max, margins and borders in the enclosing box first.
// The Grid retains its final client layout; position and clip it at client
// before painting. Translate scrollable content by -offset; scrollbar
// appearance and the stationary outer background belong to the host.
[[nodiscard]] Result<GridScrollport> layout_grid_scrollport(
    const GridElement& root, GridScrollbarOptions options, LayoutInput input = {});

} // namespace cgpui
