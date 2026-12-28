#pragma once

#include "element_flex_axes_internal.hpp"
#include "element_flex_break_bands_internal.hpp"
#include "cgpui/ui/flex_fragment_flow.hpp"

namespace cgpui::flex_detail {

// Resolves a child's stored logical edges in the fragmentation root's
// block direction, preserving the order-modified identity of its items.
struct FragmentContext {
  static Result<FlexBreakPlan> plan(const FlexElement&, GridFragmentainer, Axis block);
  static FragmentSlots opposed(const FragmentSlots&, BreakBands&, float border_size);
};

[[nodiscard]] Result<FlexFragmentFlow> flex_fragment_flow(
    const FlexElement&, float extent, float first, GridFragmentainer, bool reverse);

} // namespace cgpui::flex_detail
