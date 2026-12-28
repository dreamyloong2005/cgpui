#pragma once

#include "cgpui/core/geometry.hpp"

#include <optional>

namespace cgpui {
class Element;

// Host-provided scroll geometry in the grid's margin-box coordinates.
// The default movement limit is the grid's content box. The host can
// supply a different containing block and update either rectangle on
// relayout. Each physical axis can come from a different scroll ancestor.
struct GridStickyPosition {
  Rect scrollport;
  std::optional<Rect> containing_block;
};

// Resolve physical relative offsets against a definite containing block.
// A block host can use this after stretching, without changing flow sizes.
[[nodiscard]] Point grid_relative_offset(const Element& element, Size basis,
                                         bool reverse_x = false, bool reverse_y = false);

} // namespace cgpui
