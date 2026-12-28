#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/ui/grid_used_tracks.hpp"
#include "cgpui/ui/layout.hpp"

#include <string>
#include <vector>

namespace cgpui {

// A scroll container can establish a different initial edge than a
// normal, visible-overflow box. It does not change the writing mode.
enum class GridLayoutHost { normal, scrollport };

struct GridFragment {
  Rect clip; // Physical clip in local layout coordinates.
  float block_offset = 0;
  float remaining = 0;
  bool forced_after = false;
};

struct GridLayout {
  LayoutOutput box;
  Rect content;
  GridWritingMode writing_mode = GridWritingMode::horizontal_tb;
  GridUsedTracks columns;
  GridUsedTracks rows;
  std::vector<GridBreak> row_breaks;
  // In-flow subgrids, in order-modified document order, in local coordinates.
  std::vector<GridLayout> subgrids;
  // Physical scrollable extent including padding, excluding outer margins.
  // Starts at the logical start corner, flipped on reversed lane axes.
  Size scroll_size;
  bool rtl = false;
  std::vector<GridItemBreaks> item_breaks;
  GridBreaks container_breaks;
  bool monolithic = false; // No internal break opportunities (CSS Break §4.1).
  // CSSOM shorthands for this layout's source; GridLayout{} uses computed lists.
  [[nodiscard]] Result<std::string> resolved_template_css(const GridTemplate& source) const;
  [[nodiscard]] Result<std::string> resolved_grid_css(const GridTemplate& source) const;
  // Slice the already laid-out content; row_breaks.front/back propagate
  // to the enclosing fragmentation context.
  [[nodiscard]] Result<std::vector<GridFragment>> fragments(float page_extent) const;
  // first_extent is the unused space on the current page. A zero-length
  // leading clip defers the grid. Use columns for an orthogonal host.
  [[nodiscard]] Result<std::vector<GridFragment>> fragments(
      float page_extent, float first_extent, GridFragmentainer host = GridFragmentainer::page,
      bool columns_axis = false) const;
  [[nodiscard]] std::vector<GridBreak> break_points(
      GridFragmentainer host, bool columns_axis = false) const;
};

// Eased progress may extrapolate beyond [0, 1]. Incompatible lists,
// line names and discrete grid properties switch at 0.5.
[[nodiscard]] GridTemplate interpolate_grid(const GridTemplate& from,
                                             const GridTemplate& to, float progress);
// Compose one additive keyframe with its underlying computed values
// before interpolating. Incompatible components use the keyframe value.
[[nodiscard]] GridTemplate add_grid(const GridTemplate& underlying, const GridTemplate& value);
[[nodiscard]] GridPlacement interpolate_grid_placement(
    const GridPlacement& from, const GridPlacement& to, float progress);

} // namespace cgpui
