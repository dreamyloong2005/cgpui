#pragma once
#include "element_grid_fragment_allocation_internal.hpp"
#include "element_grid_fragment_anchor_internal.hpp"
#include <map>
namespace cgpui::grid_detail {
// Borrowed element identities are confined to one layout_grid_fragment_flow call.
struct FragmentSources {
  bool columns = false, line_boxes = false, forced_stack = false;
  std::vector<bool> growable;
  std::vector<double> offsets;
  std::vector<FragmentAllocation> items;
  std::vector<FragmentAnchor> anchors;
  std::map<const Element*, FragmentSources> nested;
  GridFragmentainer host = GridFragmentainer::page;
  float limit = 0; // Resolved content-box ceiling for clipped continuations.
  GridLayout layout; // Only per-grid fragmentation data; never recursive copies of subgrids.
};

} // namespace cgpui::grid_detail
