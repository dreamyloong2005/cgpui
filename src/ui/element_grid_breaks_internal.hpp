#pragma once

#include "cgpui/ui/grid_breaks.hpp"

namespace cgpui::grid_detail {

[[nodiscard]] GridBreak effective_break(GridBreak value, GridFragmentainer host);
[[nodiscard]] bool avoid_inside(const GridBreaks& rules, GridFragmentainer host);

} // namespace cgpui::grid_detail
