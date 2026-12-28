#pragma once

#include <optional>

namespace cgpui {

enum class GridBreak {
  automatic, avoid, force, avoid_page, avoid_column, avoid_region,
  page, column, region, left, right, recto, verso, all
};

struct GridBreaks {
  GridBreak before = GridBreak::automatic;
  GridBreak after = GridBreak::automatic;
  bool avoid_inside = false;
  GridBreak inside = GridBreak::automatic; // Target-specific avoidance.

  // Positive line counts. Absence inherits; the initial value is 2.
  std::optional<int> widows, orphans;
  void inherit_lines(const GridBreaks& parent);
};

} // namespace cgpui
