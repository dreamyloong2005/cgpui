#pragma once

#include "cgpui/ui/grid_placement.hpp"
#include "cgpui/ui/grid_containment.hpp"
#include "cgpui/ui/grid_justify_items.hpp"
#include "cgpui/ui/grid_lane_style.hpp"
#include "cgpui/ui/grid_track.hpp"

#include <optional>
#include <string>
#include <vector>

namespace cgpui {

enum class GridAutoFlow { row, row_dense, column, column_dense };

// inline_grid is the shrink-to-fit fallback for an automatic inline size.
enum class GridSizing { automatic, min_content, max_content, fit_content, inline_grid, stretch };
using GridInlineSizing = GridSizing;

// Logical intrinsic constraints supplement the absolute Style limits.
// Automatic means no intrinsic override (min: auto, max: none).
struct GridSizingLimits {
  GridSizing minimum = GridSizing::automatic;
  GridSizing maximum = GridSizing::automatic;
};

using GridLineNames = std::vector<std::vector<std::string>>;

// Insert a repeated group before a zero-based track in the base template.
// Adjacent copies merge names on their shared line.
struct GridRepeat {
  int before = 0;
  std::vector<GridTrack> tracks;
  GridLineNames names;
  int count = 1;
  GridTrack::Repeat mode = GridTrack::Repeat::fixed;
  std::vector<std::string> before_names;
  std::vector<std::string> after_names;
};

struct GridTemplate {
  std::vector<GridTrack> columns;
  std::vector<GridTrack> rows;
  std::vector<GridTrack> auto_columns;
  std::vector<GridTrack> auto_rows;
  std::vector<std::string> areas;
  GridLineNames column_names;
  GridLineNames row_names;
  GridAutoFlow flow = GridAutoFlow::row;
  std::optional<float> column_gap, row_gap;
  std::optional<float> column_gap_percent, row_gap_percent;
  GridDistribution justify_content = GridDistribution::stretch;
  GridDistribution align_content = GridDistribution::stretch;
  GridAlign justify_items = GridAlign::stretch;
  GridAlign align_items = GridAlign::stretch;
  GridWritingMode writing_mode = GridWritingMode::horizontal_tb;
  bool rtl = false;
  bool subgrid_columns = false;
  bool subgrid_rows = false;
  std::vector<GridRepeat> column_repeats;
  std::vector<GridRepeat> row_repeats;
  // The original GPUI grid uses equal zero-minimum tracks and fills
  // all cells. CSS grids honor the automatic minimum and specified sizes.
  bool automatic_minimum = false;
  GridInlineSizing inline_sizing = GridInlineSizing::automatic;
  GridSizing block_sizing = GridSizing::automatic;
  GridSizingLimits inline_limits, block_limits;
  GridTextOrientation text_orientation = GridTextOrientation::mixed;
  std::optional<GridLaneStyle> lanes;
  GridContainment containment;
  bool unsafe_justify_items = false, unsafe_align_items = false;
  bool unsafe_justify_content = false, unsafe_align_content = false;
  GridLegacy legacy_justify_items = GridLegacy::none;
  GridCalculation column_gap_calculation, row_gap_calculation;
  GridBaselineFallback baseline_fallback = GridBaselineFallback::prefer_natural;
  std::optional<GridOverflowAxes> overflow;
  [[nodiscard]] static GridTemplate css();
  [[nodiscard]] GridJustifyItems computed_justify_items() const;
  [[nodiscard]] bool used_rtl() const;
  [[nodiscard]] bool axis_reversed(bool columns_axis) const;
  // Eligibility only: a parent assignment is still required by §7.2.
  [[nodiscard]] bool shares_axis(bool columns_axis) const;
};

// Area rows must have equal width and each named region must be rectangular.
[[nodiscard]] bool valid_grid_areas(const std::vector<std::string>& rows);

} // namespace cgpui
