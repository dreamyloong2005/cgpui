#pragma once

#include "element_flex_axes_internal.hpp"
#include "element_flex_break_bands_internal.hpp"

namespace cgpui::flex_detail {

[[nodiscard]] bool independent_flow(const FlexElement& child, const BreakBands&,
                                    const FragmentSlots&, Axis parent);

[[nodiscard]] std::vector<FlexBreakpoint> inside_points(
    const FlexElement& child, const BreakBands& groups, const FragmentSlots& slots,
    Axis parent, GridFragmentainer host);

void merge_inside(std::vector<FlexBreakpoint>& points, const BreakBands& groups,
                  const FragmentSlots& slots, std::size_t begin, std::size_t end,
                  float total, FlexBreak inside);

} // namespace cgpui::flex_detail
