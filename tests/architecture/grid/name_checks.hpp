#pragma once

#include "../framework_fixes_checks.hpp"
#include "typed_name_checks.hpp"

namespace framework_checks {
inline void check_grid_names() {
  check_grid_typed_names();
  check_limits({
    {"src/ui/grid_area_cells.cpp", 55},
    {"src/ui/grid_area_cells_internal.hpp", 20},
    {"tests/ui/grid_area_tokens_test.cpp", 85},
    {"src/ui/grid_used_tracks.cpp", 35},
    {"tests/ui/grid_resolved_names_test.cpp", 100},
    {"src/ui/element_grid_subgrid_name_repeat.cpp", 70},
    {"tests/ui/grid_name_repeat_test.cpp", 95},
    {"tests/ui/grid_subgrid_area_axes_test.cpp", 95},
    {"tests/ui/grid_css_line_numbers_test.cpp", 105},
  });
  require(has(read("src/ui/grid_css_placement.cpp"), "result.number = clamped_integer(in)") &&
              has(read("src/ui/grid_css_value_lines.cpp"), "item_property(name, in, item)") &&
              !has(read("src/ui/grid_css_placement.cpp"), "track_limit") &&
              !has(read("src/ui/grid_css_value_lines.cpp"), "track_limit"),
          "Grid-line numbers share the authored integer range before layout clips the area");
  const auto used = read("src/ui/grid_used_tracks.cpp");
  require(has(used, "GridUsedTracks::resolved_css()") && has(used, "grid_css::line_names_text(") &&
              has(read("src/ui/grid_css_serialize_tracks.cpp"), "std::string line_names_text(") &&
              !has(read("src/ui/element_grid_snapshot.cpp"), "GridUsedTracks::resolved_css()"),
          "used and specified grid tracks share a single line-name formatter, outside layout");
  const auto repeat = read("src/ui/element_grid_subgrid_name_repeat.cpp");
  require(has(repeat, "fixed_line_count(names, groups)") &&
              has(read("src/ui/element_grid_subgrid_span.cpp"), "fixed_line_count(names, groups)") &&
              has(read("src/ui/element_grid_subgrid_names.cpp"), "append_subgrid_names(") &&
              !has(read("src/ui/grid_css_tracks.cpp"), "lines.push_back(line)"),
          "subgrid name repeats must expand on the shared axis and use the automatic span count");
  const auto cells = read("src/ui/grid_area_cells.cpp");
  const auto tokens = read("src/ui/grid_css_tokens.cpp");
  require(has(tokens, "auto value = name(c)") && has(tokens, "Kind::string, start") &&
              has(tokens, "consume_escape(") &&
              has(read("src/ui/grid_css_escapes.cpp"), "void consume_escape(") &&
              has(read("tests/ui/mcpp.toml"), "grid_css_eof_test.cpp") &&
              has(read("src/ui/grid_css_template.cpp"), "g.areas.push_back(in.next().text)") &&
              !has(cells, "Kind::string") && !has(cells, "tokenize("),
          "Grid area cells consume decoded string tokens; CSS escapes and EOF belong in the lexer");
  require(has(cells, "next_area_cell(") && has(cells, "std::string area_row_text(") &&
              has(read("src/ui/element_grid_areas.cpp"), "grid_css::next_area_cell(") &&
              has(read("src/ui/grid_css_lanes_shorthand.cpp"), "next_area_cell(") &&
              has(read("src/ui/grid_css_value_template.cpp"), "area_row_text(") &&
              has(read("src/ui/grid_css_serialize.cpp"), "area_row_text(") &&
              has(read("tests/ui/mcpp.toml"), "grid_resolved_shorthand_test.cpp") &&
              has(read("src/ui/grid_resolved_shorthand.cpp"), "grid_css::area_row_text("),
          "Grid area validation, layout and serialization must agree on cell boundaries");
}
} // namespace framework_checks
