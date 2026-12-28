#pragma once

#include "element_flex_break_bands_internal.hpp"

namespace cgpui::flex_detail {

void project_rows(std::vector<FlexRowBreaks>& rows, const BreakBands& groups, const FragmentSlots& slots,
                  float total, float border_size, bool reverse, FlexBreak inside, std::span<const Band> bands,
                  std::size_t first = 0);

} // namespace cgpui::flex_detail
