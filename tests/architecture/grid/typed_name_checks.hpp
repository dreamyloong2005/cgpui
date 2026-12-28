#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_grid_typed_names() {
  check_limits({
    {"src/ui/grid_css_serialize_sections.cpp", 120},
    {"src/ui/grid_repeat_order_internal.hpp", 30},
    {"src/ui/grid_repeat_order.cpp", 35},
    {"tests/ui/grid_typed_repeat_names_test.cpp", 85},
    {"tests/ui/grid_interpolation_order_test.cpp", 85},
    {"tests/ui/grid_template_limits_test.cpp", 110},
  });
  const auto sections = read("src/ui/grid_css_serialize_sections.cpp");
  require(has(read("src/ui/element_grid_repeat.cpp"), "RepeatOrder") &&
              !has(read("src/ui/grid_css_template.cpp"), "track_limit") &&
              has(read("tests/ui/mcpp.toml"), "grid_template_limits_test.cpp"),
          "Only used layout clips ordered repeats and area templates at the Grid track limit");
  require(has(sections, "RepeatOrder") &&
              has(read("src/ui/element_grid_interpolation_sections.cpp"), "RepeatOrder") &&
              has(read("src/ui/element_grid_subgrid_name_repeat.cpp"), "RepeatOrder") &&
              has(read("src/ui/grid_repeat_order.cpp"), "stable_sort(") &&
              has(read("tests/ui/mcpp.toml"), "grid_interpolation_order_test.cpp"),
          "Interpolation, serialization and subgrid layout must use the same stable section order");
  require(has(sections, "std::string track_text(") && has(sections, "pattern_text(") &&
              has(sections, "line_names_text(") &&
              !has(read("src/ui/grid_css_serialize_tracks.cpp"), "std::string track_text(") &&
              has(read("tests/ui/mcpp.toml"), "grid_typed_repeat_names_test.cpp"),
          "Expanded line indices belong to track-list serialization, not individual track formatting");
}

} // namespace framework_checks
