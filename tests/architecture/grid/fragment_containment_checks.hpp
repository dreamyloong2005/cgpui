#pragma once

#include "../framework_fixes_checks.hpp"
#include "fragment_block_checks.hpp"
#include "fragment_wrapper_checks.hpp"
#include "fragment_paint_checks.hpp"

namespace framework_checks {
inline void check_grid_fragment_containment() {
  check_grid_fragment_blocks();
  check_grid_fragment_wrappers();
  check_grid_fragment_paint();
  check_limits({
    {"tests/architecture/grid/fragment_containment_checks.hpp", 30},
    {"src/ui/element_grid_fragment_monolithic.cpp", 50},
    {"tests/ui/grid_fragment_size_containment_test.cpp", 110},
  });
  const auto snapshot = read("src/ui/element_grid_snapshot.cpp");
  const auto mono = read("src/ui/element_grid_fragment_monolithic.cpp");
  require(has(read("include/cgpui/ui/grid_layout.hpp"), "bool monolithic") &&
              has(snapshot, "t_.containment.contains_size(false)") &&
              has(read("src/ui/element_grid_fragments.cpp"), "layout.monolithic") &&
              has(read("src/ui/element_grid_fragment_flow.cpp"), "paginate_monolithic(") &&
              has(mono, "place_track(") && !has(mono, "layout_grid(") &&
              has(read("tests/ui/mcpp.toml"), "grid_fragment_size_containment_test.cpp"),
          "Monolithic Grid pagination must slice continuous geometry rather than reflow child tracks");
}
} // namespace framework_checks
