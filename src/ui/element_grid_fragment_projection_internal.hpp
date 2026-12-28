#pragma once

#include "cgpui/ui/grid_layout.hpp"

namespace cgpui::grid_detail {

// A forced parent cut can leave no fitting track in a continuation.
// Keep earliest destinations by child line; equal source offsets (zero
// tracks) need not indicate the same page. Never edit the snapshot.
struct FragmentProjection {
  GridLayout layout;
  std::vector<std::size_t> earliest;
};

} // namespace cgpui::grid_detail
