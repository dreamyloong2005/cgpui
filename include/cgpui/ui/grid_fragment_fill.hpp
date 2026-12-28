#pragma once

#include <cstddef>

namespace cgpui {

// Extra solid-background strip, not a second content clip. Use the item
// path and cross-axis bounds of slices[slice_index]. Paint its background
// only, at [offset, offset + extent) in the destination fragmentainer.
struct GridFragmentFill {
  std::size_t slice_index, page_index;
  float offset, extent;
};

} // namespace cgpui
