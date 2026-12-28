#pragma once

#include "cgpui/ui/detail/flex_fragment_slots.hpp"
#include "cgpui/ui/flex_breaks.hpp"

#include <span>

namespace cgpui::flex_detail {

struct Band {
  float start, end;
  FlexBreak before, after;
};

void project_breaks(std::span<const Band> bands, const FragmentSlots& slots, float total,
                    bool reverse, FlexBreak inside, FlexBreak& before, FlexBreak& after,
                    std::vector<FlexBreakpoint>& points);

} // namespace cgpui::flex_detail
