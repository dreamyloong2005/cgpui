#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_table_ink() {
  check_limits({
    {"tests/architecture/flex/table_ink_checks.hpp", 45},
    {"tests/ui/flex_wpt_table_ink.hpp", 110},
    {"scripts/dev/flex_wpt_support/table_ink.py", 75},
    {"scripts/dev/flex_wpt_support/table_ink_source.py", 70},
    {"scripts/dev/flex_wpt_support/table_ink_stream.py", 100},
    {"scripts/dev/flex_wpt_support/table_ink_glyphs.py", 55},
    {"tests/ci/flex_wpt_table_ink_test.py", 120},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto query = read(dir + "table_ink_source.py");
  const auto draw = read("tests/ui/flex_wpt_table_ink.hpp");
  const auto check = read(dir + "table_ink.py");
  const auto stream = read(dir + "table_ink_stream.py");
  require(has(read(dir + "panel_palette.py"), "table_ink_source.requests(") &&
              has(query, "panel table ") && has(query, "measure_text") &&
              !has(query, "expected") && !has(query, "reference") && !has(draw, "expected") &&
              has(draw, "read_node(") && has(draw, "update_node(") && has(draw, "tree->layout(input)") &&
              has(draw, "body.paint(list)") && has(draw, "grid_wpt::paint_glyphs(") &&
              has(draw, "cmd.clip_rect") && has(draw, "replace_text(measured_text("),
          "observe live table sizing, cell content and actual glyph coverage through the block stacking context");
  require(has(read(dir + "panel_ink.py"), "table_ink.compare(") &&
              has(check, "compare_boxes(case, frames + measures)") && has(check, "match=pixels == target") &&
              has(check, "table_ink_stream.decode(") && has(stream, "table_ink_glyphs.label(") &&
              has(stream, "square_border.clipped(") && has(stream, "panel_surface.sides(") &&
              has(read(dir + "table_ink_glyphs.py"), "not any(mask)"),
          "require both original table geometry and complete ink, even when a cell clips all of its contents");
}

} // namespace framework_checks
