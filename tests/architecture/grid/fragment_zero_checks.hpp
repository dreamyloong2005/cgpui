#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_fragment_zero() {
  check_limits({
    {"tests/architecture/grid/fragment_zero_checks.hpp", 25},
    {"tests/ui/grid_fragment_zero_test.cpp", 145},
  });
  const auto flow = read("src/ui/element_grid_fragment_flow.cpp");
  const auto slices = read("src/ui/element_grid_fragment_items.cpp");
  const auto spans = read("src/ui/element_grid_fragment_spans.cpp");
  require(has(read("src/ui/element_grid_fragment_items_internal.hpp"), "double fragment_start") &&
              has(flow, "plan.start(i, cursor, axis.fragment_start") &&
              has(slices, "position > fragment_start") && has(spans, "axis.fragment_start = dest") &&
              !has(read("include/cgpui/ui/grid_fragment_flow.hpp"), "fragment_start") &&
              has(read("tests/ui/mcpp.toml"), "grid_fragment_zero_test.cpp"),
          "Page edge ownership must stay local to each fragment flow and spanning continuation");
}
} // namespace framework_checks
