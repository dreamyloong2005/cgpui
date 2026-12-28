#pragma once
#include <cstddef>
#include <vector>

namespace cgpui {
class Element;
class StyledElement;

namespace grid_detail {
// A direct child has an empty path. Keep the source indices and line
// references separate: only the latter change meaning across a break.
struct FragmentAnchor {
  std::size_t index;
  int from, to; // Negative for an auto edge.
  const Element* child;
  std::vector<std::size_t> descendants;
  const StyledElement* block = nullptr;
  const Element* previous = nullptr;
  bool rtl = false;
};
} // namespace grid_detail
} // namespace cgpui
