#pragma once

#include "cgpui/ui/grid_alignment.hpp"
#include "cgpui/ui/grid_breaks.hpp"
#include "cgpui/ui/grid_item_box.hpp"
#include "cgpui/ui/grid_item_limits.hpp"
#include "cgpui/ui/grid_overflow.hpp"
#include "cgpui/ui/grid_position_offsets.hpp"
#include "cgpui/ui/grid_writing_mode.hpp"
#include <optional>
#include <string>
namespace cgpui {
// One-based; zero means auto or bare ident; negatives count from the end.
struct GridAxisPlacement {
  int start = 0, end = 0;
  int span = 1;
  std::string start_name, end_name, span_name;
  bool explicit_span = false, span_start = false;
};
struct GridPlacement {
  GridAxisPlacement column, row;
  std::string area;
  int order = 0;
  GridAlign justify_self = GridAlign::automatic, align_self = GridAlign::automatic;
  GridAutoMargins auto_margins;
  GridEdgeFlags explicit_insets;
  GridBreaks breaks;
  GridAuthoredZeros zeros;
  // Omitted item axes inherit the container's writing mode and direction.
  std::optional<GridWritingMode> writing_mode;
  std::optional<bool> rtl;
  std::optional<GridAspectRatio> aspect_ratio;
  // CSS Grid §6.6: computed overflow defaults to the item's Style::overflow.
  std::optional<bool> scrollable_x, scrollable_y;
  GridEdgeSizes margin, padding;
  bool stack_level_zero = false; // Explicit relative positioning or z-index:0.
  bool relative_container = false; // .relative() on a horizontal CSS Grid block item.
  // Non-grid absolute containing block, relative to the grid's margin box.
  std::optional<Rect> external_containing_block;
  GridItemLimits limits;
  bool min_width_max_content = false, min_height_max_content = false;
  GridEdgeSizes inset; // Sticky percentages use the scrollport, otherwise the grid area.
  std::optional<GridStickyPosition> sticky;
  GridContentBaseline content_baseline = GridContentBaseline::none;
  std::optional<GridTextOrientation> text_orientation;
  // Explicit unsafe opts out of automatic overflow safety (CSS Align §4.4).
  bool unsafe_justify_self = false, unsafe_align_self = false;
  // Relative positioning alone joins the positioned paint phase but does not isolate descendants.
  bool explicit_zero_z_index = false;
  std::optional<int> z_index; // CSS auto is absent. Zero establishes a stacking context.
  std::optional<GridOverflowAxes> overflow;
};

} // namespace cgpui
