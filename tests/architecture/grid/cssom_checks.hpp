#pragma once

#include "../framework_fixes_checks.hpp"
#include "alignment_syntax_checks.hpp"
#include "name_checks.hpp"
#include "overflow_checks.hpp"

namespace framework_checks {

inline void check_grid_cssom() {
  check_grid_alignment_syntax();
  check_grid_names();
  check_grid_overflow();
  check_limits({
    {"tests/architecture/grid/name_checks.hpp", 55},
    {"src/ui/grid_css_fields_internal.hpp", 35},
    {"src/ui/grid_css_value.cpp", 105}, {"src/ui/grid_css_value_fields.cpp", 90},
    {"src/ui/grid_css_value_logical.cpp", 95},
    {"src/ui/grid_css_value_internal.hpp", 80},
    {"src/ui/grid_css_value_lines.cpp", 175},
    {"src/ui/grid_css_value_math.cpp", 175},
    {"src/ui/grid_css_value_related.cpp", 175},
    {"src/ui/grid_css_serialize_containment.cpp", 55}, {"tests/ui/grid_css_containment_test.cpp", 95},
    {"src/ui/grid_css_display_value.cpp", 100}, {"src/ui/grid_css_display_value_internal.hpp", 20},
    {"tests/ui/grid_css_non_grid_test.cpp", 100},
    {"tests/ui/grid_css_precision_test.cpp", 75},
    {"src/ui/grid_css_value_template.cpp", 175},
    {"src/ui/grid_css_value_text.cpp", 175},
    {"src/ui/grid_css_value_tracks.cpp", 175},
    {"include/cgpui/ui/grid_tree_style.hpp", 45},
    {"src/ui/grid_css_inheritance.cpp", 75},
    {"src/ui/grid_tree_style.cpp", 80},
  });
  require(has(read("src/ui/grid_css_serialize_containment.cpp"), "containment_value(") &&
              has(read("src/ui/grid_css_serialize.cpp"), "containment_value(") &&
              has(read("src/ui/grid_css_value_related.cpp"), "containment_value(") &&
              has(read("tests/ui/mcpp.toml"), "grid_css_containment_test.cpp"),
          "Grid templates and CSSOM must share the containment serializer");
  require(has(read("src/ui/grid_css_serialize_tracks.cpp"), "std::string number(float value)") &&
              has(read("tests/ui/mcpp.toml"), "grid_css_precision_test.cpp") &&
              !has(read("src/ui/element_grid_sizing.cpp"), "grid_css::number("),
          "Round CSS numbers in the shared serializer, never during track sizing");
  require(has(read("src/ui/grid_css_display.cpp"), "DisplayUse::grid_item") &&
              has(read("src/ui/grid_css_value_related.cpp"), "DisplayUse::cssom") &&
              has(read("src/ui/grid_css_display_value.cpp"), "parse_display_value("),
          "Grid items and CSSOM must share the display grammar, not the blockification step");
  require(has(read("src/ui/grid_css_fields_internal.hpp"), "enum Field") &&
              has(read("src/ui/grid_css_value_fields.cpp"), "Fields longhands(") &&
              !has(read("src/ui/grid_css_value.cpp"), "field_names[]") &&
              has(read("src/ui/grid_css_value_logical.cpp"), "logical_axis(context, line)") &&
              has(read("src/ui/grid_css_logical.cpp"), "logical_axis(in.context, line)") &&
              has(read("src/ui/grid_css_value_text.cpp"), "crosses_logical_mapping("),
          "Grid CSSOM must preserve logical ordering and use the layout axis mapping");
  const auto live = read("include/cgpui/ui/grid_tree_style.hpp");
  require(!has(live, "element_tree.hpp") && !has(live, "_internal.hpp") &&
              !has(live, "GridComputedStyle::value(") &&
              has(read("src/ui/grid_tree_style.cpp"), "GridComputedStyle::value(") &&
              has(read("tests/ui/grid_wpt_detached.hpp"), "reconcile_children(") &&
              !has(read("tests/ui/grid_wpt_values.hpp"), "reconcile_children("),
          "live Grid CSS declarations must be independent of the lifecycle WPT adapter");
}

} // namespace framework_checks
