#pragma once
#include "cgpui/core/geometry.hpp"
#include "cgpui/ui/flex_basis.hpp"
#include "cgpui/ui/grid_item_box.hpp"
#include "cgpui/ui/grid_containment.hpp"

namespace cgpui {

// CSS logical directions, independent of the physical row()/column() helpers.
enum class FlexFlow { row, row_reverse, column, column_reverse };
enum class FlexWrap { nowrap, wrap, wrap_reverse };
enum class FlexWritingMode { horizontal_tb, vertical_rl, vertical_lr, sideways_rl, sideways_lr };
enum class FlexAlign {
  automatic, normal, stretch, flex_start, flex_end, start, end, self_start, self_end,
  center, left, right, baseline, last_baseline, space_between, space_around, space_evenly
};

struct FlexStyle {
  FlexFlow direction = FlexFlow::row;
  FlexWrap wrap = FlexWrap::nowrap;
  FlexAlign justify_content = FlexAlign::normal;
  FlexAlign align_items = FlexAlign::stretch;
  FlexAlign align_content = FlexAlign::normal;
  bool safe_justify = false, safe_items = false, safe_content = false;
  float row_gap = 0, column_gap = 0;
  float row_gap_percent = 0, column_gap_percent = 0;
  bool inline_flex = false;
  FlexWritingMode writing_mode = FlexWritingMode::horizontal_tb;
  bool rtl = false;
  bool upright = false;
  bool balance = false;
  int line_count = 1;
  bool sideways_text = false;
  bool legacy_box = false;
  // The host supplies one logical line height for an empty editable box.
  float empty_line_height = 0;
  // If nonempty these replace the corresponding linear gap.
  GridCalculation row_gap_calculation, column_gap_calculation;
};

struct FlexItem {
  float grow = 0, shrink = 1;
  FlexBasis basis;
  int order = 0;
  FlexAlign align_self = FlexAlign::automatic;
  bool safe_self = false;
  GridAutoMargins auto_margins;
  GridAuthoredZeros zeros;
  bool border_box = false;
  bool collapsed = false;
  bool float_left = false; // Float in a block formatting context; ignored on a flex item.
  bool inline_block = false; // Atomic inline in normal flow; blockified as a flex item.
  bool nowrap = false; // Suppress soft breaks between atomic inline children in a block.
  bool min_width_max_content = false, min_height_max_content = false;
  GridContainment containment;
  // A viewBox can supply just a ratio; the 300 × 150 fallback alone cannot.
  bool svg_ratio_only = false, svg_no_ratio = false;
  // HTML quirks mode: percentage heights may skip auto-height block
  // ancestors, but never skip the flex item that contains them.
  bool quirks_percentage_height = false;
  // Reserved by a classic scroll host inside its padding box. Physical
  // vertical bar width and horizontal bar height; overlays reserve zero.
  Size scrollbar_gutters{};
  float box_flex = 0; // Independent of flex-grow/shrink; used only by a legacy parent.
  int box_ordinal_group = 1;
  bool float_right = false, clear_both = false; // Normal flow only; ignored on flex items.
};

} // namespace cgpui
