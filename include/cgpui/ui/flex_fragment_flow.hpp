#pragma once

#include "cgpui/ui/flex_fragment.hpp"
#include "cgpui/ui/grid_breaks.hpp"

#include <memory>

namespace cgpui {

struct FlexFragmentFlow;

// Fragment i is on page first_page + i. For a parallel run, apply the physical block
// clip only to the listed direct children, preserving their inline overflow.
// Empty children denotes a single run for the entire container.
struct FlexFragmentRun {
  std::vector<std::size_t> children;
  std::vector<FlexFragment> fragments;
  FlexBreak before = FlexBreak::automatic, after = FlexBreak::automatic;
  std::size_t first_page = 0;
  float first_offset = 0; // First slice's block offset within that page's available area.
  // When a single child has parallel flows, fragments describe the space
  // occupied by their join. Descendant clips live in the child flow.
  std::shared_ptr<const FlexFragmentFlow> nested;
  float nested_inset = 0;
};

struct FlexFragmentFlow {
  FlexBreak before = FlexBreak::automatic, after = FlexBreak::automatic;
  std::vector<FlexFragmentRun> runs;
  std::size_t page_count = 0;
};

// Query after layout. Handle outer before/after in the containing flow.
// A forced cut in one column does not split any other column's children.
[[nodiscard]] Result<FlexFragmentFlow> flex_fragment_flow(
    const FlexElement& root, float extent, float first_extent,
    GridFragmentainer host = GridFragmentainer::page);

} // namespace cgpui
