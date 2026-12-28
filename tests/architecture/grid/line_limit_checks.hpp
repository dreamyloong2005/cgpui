#pragma once
#include "../framework_fixes_checks.hpp"

namespace framework_checks {
inline void check_grid_line_limits() {
  check_limits({
    {"tests/architecture/grid/line_limit_checks.hpp", 30},
    {"include/cgpui/ui/grid_break_rules.hpp", 30},
    {"src/ui/grid_break_rules.cpp", 20},
    {"tests/ui/grid_css_line_limits_test.cpp", 95},
  });
  const auto rules = read("include/cgpui/ui/grid_break_rules.hpp");
  const auto breaks = read("src/ui/grid_css_breaks.cpp");
  require(has(read("include/cgpui/ui/grid_breaks.hpp"), "cgpui/ui/grid_break_rules.hpp") &&
              has(rules, "struct GridBreaks") && !has(rules, "GridBreaks::inherit_lines(") &&
              has(read("src/ui/grid_break_rules.cpp"), "GridBreaks::inherit_lines(") &&
              has(breaks, "line_limit(Cursor& in)") && has(breaks, "clamped_integer(in)") &&
              has(read("src/ui/grid_css_placement.cpp"), "line_limit(in)") &&
              has(read("src/ui/grid_css_inheritance.cpp"), "i == widows || i == orphans") &&
              has(read("tests/ui/mcpp.toml"), "grid_css_line_limits_test.cpp"),
          "Line counts share the break rules and CSS integer parser but inherit separately from break requests");
}
} // namespace framework_checks
