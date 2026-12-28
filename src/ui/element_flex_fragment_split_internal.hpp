#pragma once

#include "cgpui/ui/flex_fragment.hpp"
#include "element_flex_fragment_extent_internal.hpp"

namespace cgpui::flex_detail {

[[nodiscard]] Result<std::vector<FlexFragment>> split_fragments(
    Rect bounds, bool horizontal, bool reverse, FragmentMeasure measure, float extent, float first,
    std::span<const FlexBreakpoint> points);

} // namespace cgpui::flex_detail
