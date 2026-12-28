#pragma once

#include "cgpui/ui/flex_fragment_flow.hpp"
#include "element_flex_axes_internal.hpp"

namespace cgpui::flex_detail {

// A parallel child advances by the maximum occupied length on each
// sheet, not by its original border box or by the sum of all its runs.
// The incoming run.first_offset is the row's position on its sheet;
// the outgoing offset includes any overlap with a preceding row.
[[nodiscard]] Result<std::vector<FlexFragment>> nested_fragments(
    const FlexElement& root, const FlexRowBreaks& row, const FlexColumnBreaks& item,
    Axis block, float extent, float available, GridFragmentainer host, FlexFragmentRun& run);

} // namespace cgpui::flex_detail
