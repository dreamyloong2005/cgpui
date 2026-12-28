#pragma once

#include "cgpui/ui/grid_break_rules.hpp"

namespace cgpui {

enum class GridFragmentainer { page, column, region };
enum class GridBreakAxis { both, rows, columns };
struct GridItemBreaks {
  int row_start, row_end, column_start, column_end;
  GridBreaks rules;
  GridBreakAxis axis = GridBreakAxis::both; // Propagated edges only affect their own axis.
};

} // namespace cgpui
