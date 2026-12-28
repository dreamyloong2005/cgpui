#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_percentages() {
  check_limits({
    {"src/ui/element_flex_gap_internal.hpp", 12},
    {"src/ui/element_flex_gap.cpp", 40},
    {"tests/ui/flex_intrinsic_gap_cases.hpp", 60},
    {"tests/ui/flex_cyclic_edge_cases.hpp", 35},
    {"tests/ui/flex_intrinsic_contribution_cases.hpp", 75},
    {"src/ui/element_flex_cyclic_internal.hpp", 16},
    {"src/ui/element_flex_cyclic.cpp", 35},
    {"src/ui/element_flex_inline_percent.cpp", 32},
    {"tests/ui/flex_cyclic_size_cases.hpp", 55},
    {"scripts/dev/flex_wpt_support/flow_percent.py", 110},
    {"scripts/dev/flex_wpt_support/flow_percent_edges.py", 95},
    {"tests/ci/flex_wpt_flow_percent_test.py", 90},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto cyclic = read("src/ui/element_flex_cyclic.cpp");
  for (const std::string file : {"css", "nested", "constraints"})
    require(has(read("src/ui/element_flex_" + file + ".cpp"), "resolve_gaps(ctx,"),
            "all layout and intrinsic passes must share the CSS gap resolver");
  require(has(read("src/ui/element_flex_gap.cpp"), "calc.resolve(basis)") &&
              has(read("tests/ui/flex_gap_test.cpp"), "intrinsic_gap_cases::run()") &&
              has(read("tests/ui/flex_intrinsic_test.cpp"), "contribution_cases::run()"),
          "retain intrinsic gap and automatic minimum regressions");
  require(has(read("src/ui/element_flex_css.cpp"), "resolve_cyclic_edges(items, ctx, primary, intrinsic_main)") &&
              has(cyclic, "intrinsic && depends_on_inline_size(") && has(cyclic, "measure(*item.node, used, inline_size)") &&
              has(read("src/ui/element_flex_inline_percent.cpp"), "has_percentage()") &&
              has(read("tests/ui/flex_gap_test.cpp"), "cyclic_size_cases::run()") &&
              has(cyclic, "measure(*item.node, ctx, inline_size)") && !has(cyclic, "ctx.definite =") &&
              has(read(dir + "flow_percent.py"), "metrics(box, target") &&
              has(read(dir + "flow_percent_edges.py"), "padding_percent_") &&
              has(read("tests/ui/flex_gap_test.cpp"), "cyclic_edges(vertical)"),
          "resolve inline percentages after intrinsic sizing without changing parent-imposed indefiniteness");
}

} // namespace framework_checks
