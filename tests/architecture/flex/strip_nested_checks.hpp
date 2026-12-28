#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_nested_strips() {
  check_limits({
    {"tests/ui/flex_wpt_panel_words.hpp", 35},
    {"tests/ui/flex_wpt_strip_nested.hpp", 70},
    {"scripts/dev/flex_wpt_support/panel_commands.py", 30},
    {"scripts/dev/flex_wpt_support/panel_colors.py", 20},
    {"scripts/dev/flex_wpt_support/strip_nested_source.py", 45},
    {"scripts/dev/flex_wpt_support/strip_nested_styles.py", 65},
    {"scripts/dev/flex_wpt_support/strip_nested_ink.py", 45},
    {"scripts/dev/flex_wpt_support/strip_nested_edges.py", 95},
    {"scripts/dev/flex_wpt_support/strip_nested_words.py", 55},
    {"scripts/dev/flex_wpt_support/strip_classic_controls.py", 80},
    {"tests/ci/flex_wpt_strip_nested_test.py", 115},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto source = read(dir + "strip_nested_source.py");
  const auto ink = read(dir + "strip_nested_ink.py");
  const auto native = read("tests/ui/flex_wpt_strip_nested.hpp");
  require(has(source, "panel nested ") && has(source, "panel glyph ") &&
              !has(source, "expected") && !has(source, "controls") &&
              has(native, "read_node(in, nodes, 0)") && has(native, "tree->paint(list)") &&
              has(native, "words(list,") && has(native, "row_ink::draw(") &&
              has(read("tests/ui/flex_wpt_panel.hpp"), "nested_strip(in)") &&
              has(read(dir + "panel_palette.py"), "strip_nested_source.requests(") &&
              has(read(dir + "panel_ink.py"), "strip_nested_ink.compare("),
          "paint nested strips from source colors and retained Flex trees");
  require(has(ink, "compare_boxes(case, frames)") && has(ink, "strip_ink._local(") &&
              has(ink, "panel_ink.finish(") && has(read(dir + "strip_nested_edges.py"), "commands(stream)") &&
              has(read(dir + "strip_nested_words.py"), "visual_pixels.render(") &&
              !has(read(dir + "strip_classic_controls.py"), "protocol") &&
              !has(read(dir + "strip_nested_styles.py"), "protocol"),
          "compare separate native labels, Ahem runs and edge primitives without replacing layout");
}

} // namespace framework_checks
