#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "element_stack_box_internal.hpp"

namespace cgpui {

// Finalize the line's cross extent after distributing its main size.
// measured records the actual last layout; allocated includes stretch.
[[nodiscard]] StackBox resolve_flex_cross(
    const FlexElement& flex, LayoutInput input, Size content, std::span<const std::size_t> flow,
    std::span<Size> measured, std::span<Size> allocated);

} // namespace cgpui
