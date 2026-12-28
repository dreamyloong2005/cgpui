#pragma once

namespace cgpui {
class Element;
class StyledElement;

namespace grid_detail {

// Ordinary block wrappers expose their CSS descendants to the same
// Grid for layout and layer traversal. Widgets own their coordinate space.
[[nodiscard]] bool positionable_block(const StyledElement& block);
[[nodiscard]] bool establishes_block_cb(const Element& block);

} // namespace grid_detail
} // namespace cgpui
