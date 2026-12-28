#include "cgpui/ui/grid_break_rules.hpp"

namespace cgpui {

void GridBreaks::inherit_lines(const GridBreaks& parent) {
  if (!widows) widows = parent.widows;
  if (!orphans) orphans = parent.orphans;
}

} // namespace cgpui
