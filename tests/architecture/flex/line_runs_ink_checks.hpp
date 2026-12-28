#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_line_runs_ink() {
  check_limits({
    {"tests/architecture/flex/line_runs_ink_checks.hpp", 40},
    {"tests/ui/flex_wpt_line_runs_ink.hpp", 75},
    {"tests/ui/flex_wpt_line_runs_widgets.hpp", 65},
    {"scripts/dev/flex_wpt_support/line_runs_paint.py", 65},
    {"scripts/dev/flex_wpt_support/line_runs_ink_source.py", 75},
    {"scripts/dev/flex_wpt_support/line_runs_ink_widgets.py", 75},
    {"scripts/dev/flex_wpt_support/line_runs_ink_control.py", 65},
    {"scripts/dev/flex_wpt_support/line_runs_ink_clip.py", 70},
    {"tests/ci/flex_wpt_intrinsic_panels_test.py", 90},
    {"scripts/dev/flex_wpt_support/line_runs_ink.py", 70},
    {"tests/ci/flex_wpt_line_runs_ink_test.py", 100},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto host = read("tests/ui/flex_wpt_line_runs_ink.hpp");
  const auto input = read(dir + "line_runs_ink_source.py");
  const auto ink = read(dir + "line_runs_ink.py");
  require(has(host, "tree->layout(input)") && has(host, "tree->paint(list)") &&
              has(host, "flow_words(") && has(host, "layout_query(") && has(host, "row_ink::glyph(") &&
              !has(input, "expected") && !has(input, "line_runs_controls") && !has(host, "expected"),
          "retain native line probes and paint with no comparison targets in requests");
  require(has(ink, "compare_boxes(case, frames)") && has(ink, "controls.table(") &&
              has(ink, "widgets.streams(") && has(ink, "visual_pixels.render(") &&
              has(ink, "match=actual == expected") && has(read(dir + "line_runs_ink_control.py"), "word(atlas,"),
          "compare native words, hard breaks, controls and independent table tracks");
  const auto clip = read(dir + "line_runs_ink_clip.py");
  require(has(clip, "actual.read(commands,") && has(clip, "row_ink_atlas.word(") &&
              has(clip, "actual.clips == reference.clips") && has(clip, "uncut=True") &&
              has(clip, "compare_boxes(case, frames)") && has(input, "panel scroll_text 0 "),
          "observe both full and clipped percentage labels with independent glyph probes");
}
} // namespace framework_checks
