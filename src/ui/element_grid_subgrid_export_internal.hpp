#pragma once

#include "cgpui/ui/layout.hpp"

namespace cgpui::grid_detail {

struct Item;
[[nodiscard]] Size layout_bound_item(Item& item, ParentTracks& parent, LayoutInput input);

// The two indices select physical dimension and the parent's logical
// start/end track. Only a layout with shared tracks needs this output.
struct SharedLines {
  struct Line {
    int priority = 2; // matching group, opposite group, or no group
    float offset = 0; // from the subgrid's physical margin-box origin
  };
  Line edge[2][2];
};

} // namespace cgpui::grid_detail
