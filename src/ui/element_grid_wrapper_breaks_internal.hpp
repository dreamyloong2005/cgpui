#pragma once

#include "element_grid_model_internal.hpp"

#include <map>

namespace cgpui::grid_detail {

// Only the final in-flow layout owns these records. A Grid behind a
// block is not a subgrid or a direct fragment source of the outer Grid.
struct WrapperBreaks {
  struct Entry {
    bool horizontal;
    std::vector<GridBreaks> edges;
    LayoutOutput capture(const GridLayout& layout);
  };
  std::map<const Element*, Entry> grids;
  Entry* find(const Element& child);
  void append(GridLayout&, const Element&, GridItemBreaks range, bool before, bool after) const;
};

std::unique_ptr<WrapperBreaks> wrapper_breaks(const ParentTracks&);
std::vector<GridBreaks> grid_edges(const GridLayout& inner, bool columns);

} // namespace cgpui::grid_detail
