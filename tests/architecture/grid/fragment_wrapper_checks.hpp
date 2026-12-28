#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_fragment_wrappers() {
  check_limits({
    {"tests/architecture/grid/fragment_wrapper_checks.hpp", 40},
    {"src/ui/element_grid_wrapper_breaks_internal.hpp", 35},
    {"src/ui/element_grid_wrapper_breaks.cpp", 90},
    {"tests/ui/grid_fragment_wrapper_test.cpp", 110},
  });
  const auto wrapper = read("src/ui/element_grid_wrapper_breaks.cpp");
  const auto entry = read("src/ui/element_grid_layout.cpp");
  const auto blocks = read("src/ui/element_grid_block_breaks.cpp");
  const auto runs = read("src/ui/element_grid_fragment_blocks.cpp");
  require(has(read("src/ui/element_grid_break_capture.cpp"), "wrapper_breaks(binding)") &&
              has(entry, "entry->capture(layout.snapshot())") &&
              has(wrapper, "WrapperBreaks::Entry::capture(") && has(wrapper, "grid_edges(") &&
              has(read("src/ui/element_grid_break_propagation.cpp"), "grid_edges(") &&
              !has(wrapper, "layout_grid(") && !has(wrapper, "place_layout(") &&
              !has(read("include/cgpui/ui/element_grid.hpp"), "WrapperBreaks"),
          "Use the placed Grid's own edge calculation without a second layout or retained wrapper state");
  require(has(blocks, "wrappers->append(") && has(runs, "wrappers->append(") &&
              has(read("tests/ui/mcpp.toml"), "grid_fragment_wrapper_test.cpp"),
          "Wrapped edges must feed both parent propagation and internal block fragmentation");
}
} // namespace framework_checks
