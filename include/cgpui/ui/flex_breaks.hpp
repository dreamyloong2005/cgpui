#pragma once

#include "cgpui/ui/flex_breakpoint.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace cgpui {

struct FlexColumnBreaks {
  std::vector<std::size_t> children; // Source indices in order-modified order.
  FlexBreak before = FlexBreak::automatic, after = FlexBreak::automatic;
  std::vector<FlexBreakpoint> points;
  std::optional<float> nested_start; // Block offset of an independent child flow.
  float nested_after = 0; // Space following only the final continuation.
};
// Wrapped rows join all item continuations before the next row starts.
struct FlexRowBreaks {
  float start = 0, end = 0;
  FlexBreak before = FlexBreak::automatic;
  std::vector<FlexColumnBreaks> items;
};
struct FlexBreakPlan {
  FlexBreak before = FlexBreak::automatic, after = FlexBreak::automatic;
  std::vector<FlexBreakpoint> points; // Shared cuts. Use flex_fragment_flow for parallel plans.
  std::vector<FlexColumnBreaks> columns; // Independent columns or items in a single row.
  std::vector<FlexRowBreaks> rows; // In block progression; all offsets relative to the root.
  // Empty unless a wrapped column contains a nested parallel flow.
  // Indexed by columns; a serial column keeps only its ordinary points.
  std::vector<std::vector<FlexRowBreaks>> column_rows;
};

} // namespace cgpui
