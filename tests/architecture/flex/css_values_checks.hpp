#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_css_values() {
  check_limits({
    {"include/cgpui/ui/flex_basis.hpp", 35},
    {"src/ui/flex_css_context.cpp", 65},
    {"src/ui/flex_css_sample_size.cpp", 105},
    {"tests/ui/flex_css_cascade_test.cpp", 100},
    {"tests/ui/flex_css_lengths_test.cpp", 125},
    {"tests/architecture/flex/css_values_checks.hpp", 50},
  });
  const auto basis = read("include/cgpui/ui/flex_basis.hpp");
  const auto style = read("include/cgpui/ui/flex_style.hpp");
  const auto sample = read("src/ui/flex_css_sample_size.cpp");
  const auto cascade = read("src/ui/flex_css_context.cpp");
  const auto manifest = read("tests/ui/mcpp.toml");
  require(has(basis, "GridCalculation calculation") && !has(basis, "_internal.hpp") &&
              has(style, "cgpui/ui/flex_basis.hpp") && !has(style, "struct FlexBasis") &&
              has(read("src/ui/element_flex_basis.cpp"), "calculation.resolve(") &&
              has(sample, "grid_detail::Formula") && !has(sample, ".resolve(") &&
              has(read("src/ui/flex_css_animation.cpp"), "sample_size(") &&
              has(manifest, "flex_css_lengths_test.cpp"),
          "Keep dependent flex bases symbolic from declaration through animation until layout");
  require(has(cascade, "blockify(") && has(cascade, "inherit_axes(") &&
              !has(cascade, "Element") && !has(cascade, "wpt") &&
              has(read("src/ui/flex_css_parse.cpp"), "inherit_axes(") &&
              has(manifest, "flex_css_cascade_test.cpp"),
          "Resolve flex display and inherited CSS axes independently of document and layout hosts");
}

} // namespace framework_checks
