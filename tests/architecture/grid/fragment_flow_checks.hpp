#pragma once
#include "../framework_fixes_checks.hpp"
#include "fragment_containment_checks.hpp"
namespace framework_checks {
inline void check_grid_fragment_flow() {
  check_grid_fragment_containment();
  check_limits({
    {"tests/architecture/grid/fragment_flow_checks.hpp", 40},
    {"include/cgpui/ui/grid_fragment_flow.hpp", 55},
    {"src/ui/element_grid_alignment_internal.hpp", 20},
    {"src/ui/element_grid_fragment_sources_internal.hpp", 20},
    {"src/ui/element_grid_fragment_items_internal.hpp", 35},
    {"src/ui/element_grid_fragment_items.cpp", 110},
    {"src/ui/element_grid_fragment_flow.cpp", 100},
    {"tests/ui/grid_fragment_flow_test.cpp", 90},
    {"tests/ui/grid_fragment_parallel_test.cpp", 110},
    {"tests/ui/grid_fragment_deep_test.cpp", 100},
    {"tests/ui/grid_fragment_limits_test.cpp", 95},
  });
  const auto api = read("include/cgpui/ui/grid_fragment_flow.hpp");
  const auto placement = read("src/ui/element_grid_fragment_position.cpp");
  const auto flow = read("src/ui/element_grid_fragment_flow.cpp");
  const auto items = read("src/ui/element_grid_fragment_items.cpp");
  const auto suite = read("tests/ui/mcpp.toml");
  require(has(api, "struct GridItemSlice") && has(api, "descendants") && !has(api, "_internal.hpp") &&
              !has(read("include/cgpui/ui/grid_layout.hpp"), "struct GridItemSlice") &&
              has(flow, "layout_grid_fragment_flow(") && has(flow, "axis.paginate(") &&
              has(placement, "slice(item, cursor + delta, writer)") && has(items, "return paginate(*item.grid,") &&
              has(read("src/ui/element_grid_snapshot.cpp"), "binding->parent_layout->flow_") &&
              has(items, "child.fragments(") && !has(items, "layout_grid(") &&
              has(read("src/ui/element_grid_break_propagation.cpp"), "flow_->nested") &&
              has(suite, "grid_fragment_deep_test.cpp") && has(suite, "grid_fragment_position_test.cpp") &&
              has(flow, "place_track(") && has(items, "at + writer.shift") &&
              has(suite, "grid_fragment_limits_test.cpp") && has(placement, "box_limit(box,") &&
              has(suite, "grid_fragment_flow_test.cpp") && has(suite, "grid_fragment_parallel_test.cpp"),
          "Item flow pagination must consume final nested layouts independently of outer-grid clips");
}

} // namespace framework_checks
