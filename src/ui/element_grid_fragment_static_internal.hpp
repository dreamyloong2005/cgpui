#pragma once

#include "element_grid_fragment_viewport_internal.hpp"
#include <map>

namespace cgpui::grid_detail {

// An absolute child with auto insets can lie entirely outside its static
// block's clips. Project the hypothetical position, not the child ink.
struct FragmentMarkers {
  FragmentMarkers(const FragmentSources&, const FragmentViewport&, const FragmentWriter&);
  [[nodiscard]] float position(const FragmentAxis&, const FragmentAnchor&, Rect content,
                               double first, float size, float length, struct Edges limit) const;
 private:
  const FragmentWriter& writer;
  struct Run { std::size_t first = 0, count = 0; };
  std::map<std::size_t, Run> runs;
};

} // namespace cgpui::grid_detail
