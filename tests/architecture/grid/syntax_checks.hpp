#pragma once

#include "../framework_fixes_checks.hpp"
#include "page_break_checks.hpp"

namespace framework_checks {

inline void check_grid_syntax() {
  check_grid_page_break_syntax();
  check_limits({
    {"include/cgpui/ui/grid_css.hpp", 55},
    {"include/cgpui/ui/grid_css_context.hpp", 40},
    {"src/ui/grid_css_units.cpp", 100},
    {"src/ui/grid_css_writing.cpp", 65},
    {"src/ui/grid_css_writing_mode.cpp", 35},
    {"src/ui/grid_css_writing_mode_internal.hpp", 15},
    {"tests/ui/grid_css_sideways_test.cpp", 100},
    {"src/ui/grid_css_units_internal.hpp", 15},
    {"include/cgpui/ui/grid_css_variables.hpp", 30},
    {"src/ui/grid_css.cpp", 135},
    {"src/ui/grid_css_breadth.cpp", 100},
    {"src/ui/grid_css_breaks.cpp", 60},
    {"src/ui/grid_css_container_sizes.cpp", 55},
    {"src/ui/grid_css_containment.cpp", 55},
    {"src/ui/grid_css_cursor.cpp", 110},
    {"src/ui/grid_css_integer_internal.hpp", 15},
    {"tests/ui/grid_css_template_names_test.cpp", 90},
    {"src/ui/grid_css_display.cpp", 95},
    {"src/ui/grid_css_edges.cpp", 100},
    {"src/ui/grid_css_escapes.cpp", 70},
    {"src/ui/grid_css_escapes_internal.hpp", 15},
    {"tests/ui/grid_css_eof_test.cpp", 90},
    {"src/ui/grid_css_formatting.cpp", 45},
    {"src/ui/grid_css_internal.hpp", 115},
    {"src/ui/grid_css_item_minimum.cpp", 40},
    {"src/ui/grid_css_item_sizes.cpp", 65},
    {"src/ui/grid_css_lanes.cpp", 110},
    {"src/ui/grid_css_logical.cpp", 75},
    {"src/ui/grid_css_logical_internal.hpp", 15},
    {"src/ui/grid_css_lanes_shorthand.cpp", 145},
    {"src/ui/grid_css_placement.cpp", 135},
    {"src/ui/grid_css_ratio.cpp", 65},
    {"src/ui/grid_css_serialize.cpp", 155},
    {"tests/ui/grid_css_unsafe_test.cpp", 110},
    {"src/ui/grid_css_serialize_internal.hpp", 30},
    {"src/ui/grid_css_serialize_tracks.cpp", 145},
    {"src/ui/grid_css_template.cpp", 155},
    {"src/ui/grid_css_tokens.cpp", 195},
    {"src/ui/grid_css_tracks.cpp", 170},
    {"src/ui/grid_css_variables.cpp", 95},
  });
  const auto grid = read("include/cgpui/ui/element_grid.hpp");
  const auto css = read("include/cgpui/ui/grid_css.hpp");
  require(has(read("src/ui/grid_css_cursor.cpp"), "int clamped_integer(") &&
              has(read("src/ui/grid_css_tracks.cpp"), "clamped_integer(in)") &&
              has(read("src/ui/grid_css_value_tracks.cpp"), "clamped_integer(in)") &&
              has(read("src/ui/grid_css_placement.cpp"), "clamped_integer(in)"),
          "repeat parsing and serialization must share the integer limit policy with order");
  require(has(read("src/ui/grid_css_variables.cpp"), "numeric_bindings(") &&
              has(read("include/cgpui/ui/grid_css_variables.hpp"), "parse_grid_bound_template(") &&
              !has(css, "numeric_bindings("), "Grid variable substitution belongs to a separate parser");
  require(has(read("src/ui/grid_css_logical.cpp"), "void logical_edges(") &&
              has(read("src/ui/grid_css_logical.cpp"), "void logical_limit(") &&
              has(read("src/ui/grid_css_placement.cpp"), "logical_edges(name, in, item.placement)"),
          "logical item mapping must share the item cascade, not the layout pass");
  const auto context = read("include/cgpui/ui/grid_css_context.hpp");
  require(has(css, "cgpui/ui/grid_css_context.hpp") && !has(css, "struct GridCssContext") &&
              has(context, "struct GridCssContext") && !has(context, "_internal.hpp") &&
              has(read("src/ui/grid_css_writing.cpp"), "void prepare_writing(") &&
              has(read("src/ui/grid_css_units.cpp"), "float px_per_unit(") &&
              !has(read("src/ui/grid_css_breadth.cpp"), "float px_per_unit("),
          "Grid length metrics and conversion must be independent of track parsing");
  require(has(context, "GridCssProfile profile = GridCssProfile::grid") &&
              has(read("src/ui/grid_css_tracks.cpp"), "bool intrinsic_repeat(") &&
              has(read("src/ui/grid_css_value_tracks.cpp"), "void resolve_repeat_profile("),
          "Level 3 syntax and computed track handling belong to the track modules");
  require(has(grid, "cgpui/ui/grid_display.hpp") &&
              !has(read("include/cgpui/ui/grid_display.hpp"), "_internal.hpp") &&
              has(read("src/ui/grid_css_display.cpp"), "item_display_property(") &&
              has(read("src/ui/grid_css_display.cpp"), "grid_item_resolved_minimum("),
          "grid item display conversion belongs in a focused CSS module");
  require(has(read("src/ui/grid_css_formatting.cpp"), "void validate_item_flow(") &&
              has(read("src/ui/grid_css_placement.cpp"), "validate_item_flow(name, in)") &&
              has(read("src/ui/grid_css_display.cpp"), "validate_item_flow(name, in)") &&
              has(read("tests/ui/grid_wpt_inline_line.hpp"), "grid.block_baseline()"),
          "flow property validation must be shared; inline hosts must read actual Grid baselines");
}

} // namespace framework_checks
