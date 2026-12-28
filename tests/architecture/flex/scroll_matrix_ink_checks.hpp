#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_scroll_matrix_ink() {
  check_limits({
    {"tests/architecture/flex/scroll_matrix_ink_checks.hpp", 40},
    {"tests/ui/flex_wpt_scroll_matrix_ink.hpp", 95},
    {"scripts/dev/flex_wpt_support/scroll_matrix_ink.py", 55},
    {"scripts/dev/flex_wpt_support/scroll_matrix_ink_control.py", 65},
    {"scripts/dev/flex_wpt_support/scroll_matrix_ink_source.py", 55},
    {"scripts/dev/flex_wpt_support/scroll_matrix_ink_stream.py", 75},
    {"tests/ci/flex_wpt_scroll_matrix_ink_test.py", 100},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/scroll_matrix_ink");
  const auto source = read(dir + "_source.py");
  const auto host = read("tests/ui/flex_wpt_scroll_matrix_ink.hpp");
  const auto compare = read(dir + ".py");
  const auto control = read(dir + "_control.py");
  const auto stream = read(dir + "_stream.py");
  require(has(host, "tree->paint(list)") && has(host, "grid_wpt::paint_glyphs(") &&
              has(host, "cmd.clip_rect") && has(host, "node.layout_bounds()") && !has(host, "expected") &&
              has(source, "panel scroll_matrix ") && !has(source, "scroll_matrix_controls") &&
              !has(source, "expected") && !has(source, "delta"),
          "keep the scroll reference offsets and frames out of the native stroke and digit capture");
  require(has(compare, "compare_boxes(case, frames)") && has(compare, "match=actual == target") &&
              has(stream, "square_border.clipped(") && has(stream, "table_ink_glyphs.label(") &&
              has(control, "row_ink_atlas.word(") && has(control, "initial") && has(control, "delta") &&
              !has(control, "protocol") && !has(control, "layout_bounds"),
          "compare clipped subject strokes with separately scrolled and labelled inline or block controls");
}

} // namespace framework_checks
