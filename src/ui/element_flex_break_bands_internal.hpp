#pragma once

#include "cgpui/core/error.hpp"
#include "element_flex_breaks_internal.hpp"

#include <vector>

namespace cgpui { class FlexElement; }
namespace cgpui::flex_detail {

struct BreakBands {
  std::vector<Band> bands;
  std::vector<std::size_t> starts, sources;
  std::vector<std::vector<FlexBreakpoint>> interior; // Per direct item in layout order.
  std::vector<bool> parallel; // Child flows that cannot share a single set of cuts.
};

using SlotReader = const FragmentSlots& (*)(const FlexElement&);
[[nodiscard]] FlexBreak break_rule(GridBreak value, GridFragmentainer host);
[[nodiscard]] FlexBreak combine_edge(const FlexElement& box, FlexBreak own, FlexBreak edge);
[[nodiscard]] Result<BreakBands> break_bands(const FlexElement& root, bool horizontal,
                                            GridFragmentainer host, SlotReader slots);

} // namespace cgpui::flex_detail
