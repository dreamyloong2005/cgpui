#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_lengths() {
  check_limits({
    {"src/ui/element_flex_lengths_internal.hpp", 35},
    {"src/ui/element_flex_lengths.cpp", 140},
    {"tests/ui/flex_lengths_test.cpp", 130},
    {"src/ui/element_flex_axes_internal.hpp", 40},
    {"src/ui/element_flex_axes.cpp", 95},
    {"tests/ui/flex_axes_test.cpp", 135},
    {"tests/ui/flex_sideways_cases.hpp", 85},
    {"src/ui/element_flex_lines.cpp", 65},
    {"src/ui/element_flex_balance_internal.hpp", 25},
    {"src/ui/element_flex_balance.cpp", 155},
    {"tests/ui/flex_lines_test.cpp", 160},
  });
  const auto header = read("src/ui/element_flex_lengths_internal.hpp");
  const auto source = read("src/ui/element_flex_lengths.cpp");
  require(has(header, "struct LengthItem") && has(header, "float available);") &&
              !has(header, "#include \"") && has(source, "element_flex_lengths_internal.hpp") &&
              has(source, "resolve_lengths(") && !has(source, "cgpui/ui/") &&
              !has(source, "element_grid_") && !has(source, "FlexElement"),
          "resolve flexible lengths in a private numerical module independent of the element tree");
  require(has(read("tests/ui/mcpp.toml"), "flex_lengths_test.cpp") &&
              has(read("tests/ui/flex_lengths_test.cpp"), "element_flex_lengths_internal.hpp") &&
              !has(read("include/cgpui/ui/layout.hpp"), "element_flex_lengths_internal.hpp"),
          "test length resolution directly without exposing the private solver in the layout API");
  const auto axes = read("src/ui/element_flex_axes_internal.hpp");
  require(has(axes, "writing_mode(GridWritingMode") &&
              has(read("src/ui/element_flex_dimensions.cpp"), "writing_mode(*p.writing_mode)") &&
              has(read("src/ui/element_flex_scroll.cpp"), "writing_mode(*placement.writing_mode)") &&
              has(read("src/ui/element_flex_block.cpp"), "grid_inline_reversed("),
          "preserve both sideways writing modes across self alignment, block flow and scrolling");
  const auto mapping = read("src/ui/element_flex_axes.cpp");
  require(has(axes, "cgpui/ui/flex_style.hpp") && has(axes, "struct Axis") &&
              has(mapping, "Axes axes(") && has(mapping, "Distribution distribute(") &&
              has(mapping, "float offset(") && !has(mapping, "FlexElement") &&
              !has(read("include/cgpui/ui/flex_style.hpp"), "_internal.hpp") &&
              has(read("tests/ui/mcpp.toml"), "flex_axes_test.cpp"),
          "keep direction mapping and positional alignment independent of tree layout");
  const auto lines = read("src/ui/element_flex_lines.cpp");
  const auto balance = read("src/ui/element_flex_balance.cpp");
  require(has(lines, "break_lines(") && has(lines, "balance_lines(") &&
              has(balance, "balance_lines(") && !has(balance, "FlexElement") &&
              !has(balance, "resolve_lengths(") && !has(lines, "resolve_lengths(") &&
              has(read("tests/ui/mcpp.toml"), "flex_lines_test.cpp"),
          "separate flex line collection and balance from free-space distribution");
}

} // namespace framework_checks
