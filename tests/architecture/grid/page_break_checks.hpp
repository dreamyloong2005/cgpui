#pragma once
#include "../framework_fixes_checks.hpp"
#include "line_limit_checks.hpp"

namespace framework_checks {
inline void check_grid_page_break_syntax() {
  check_grid_line_limits();
  check_limits({
    {"tests/architecture/grid/page_break_checks.hpp", 25},
    {"src/ui/grid_css_page_break_internal.hpp", 20},
    {"src/ui/grid_css_page_break.cpp", 50},
    {"tests/ui/grid_css_page_break_test.cpp", 100},
  });
  require(has(read("src/ui/grid_css.cpp"), "expand_page_break(name, in)") &&
              has(read("src/ui/grid_css_value.cpp"), "page_break_value(name,") &&
              has(read("src/ui/grid_css_inheritance.cpp"), "page_break_value(name,") &&
              !has(read("src/ui/grid_css_value_fields.cpp"), "page-break-") &&
              has(read("tests/ui/mcpp.toml"), "grid_css_page_break_test.cpp"),
          "Page break aliases share modern fields, with legacy syntax only on CSS input and readback");
}
} // namespace framework_checks
