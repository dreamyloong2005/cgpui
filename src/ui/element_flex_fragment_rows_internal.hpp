#pragma once

#include "cgpui/ui/flex_fragment_flow.hpp"
#include "element_flex_axes_internal.hpp"

namespace cgpui::flex_detail {

[[nodiscard]] Result<FlexFragmentFlow> fragment_rows(const FlexElement&, FlexBreakPlan& plan, Rect bounds,
                                                      Axis block, float extent, float first, GridFragmentainer);

} // namespace cgpui::flex_detail
