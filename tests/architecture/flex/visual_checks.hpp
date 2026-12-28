#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_visual() {
  check_limits({
    {"tests/ui/flex_wpt_visual.hpp", 80},
    {"tests/ui/flex_wpt_visual_ink.hpp", 90},
    {"scripts/dev/flex_wpt_support/visual_paint.py", 45},
    {"scripts/dev/flex_wpt_support/visual_pixels.py", 115},
    {"scripts/dev/flex_wpt_support/visual_review.py", 100},
    {"scripts/dev/flex_wpt_support/visual_gallery.py", 110},
    {"tests/ci/flex_wpt_visual_test.py", 110},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto entry = read("tests/ui/flex_wpt_test.cpp");
  const auto query = read("tests/ui/flex_wpt_visual.hpp");
  const auto ink = read("tests/ui/flex_wpt_visual_ink.hpp");
  const auto request = read(dir + "visual_paint.py");
  const auto review = read(dir + "visual_review.py");
  require(has(entry, "flex_wpt::visual_query(") && has(query, "root.layout(input)") &&
              has(query, "root.paint(list)") && has(ink, "grid_wpt::paint_glyphs(") &&
              has(ink, "node->grid_baseline(") && has(ink, "metrics.underline_position"),
          "capture actual native geometry, text and atlas coverage");
  require(has(review, "evaluate.compare(") && has(review, "protocol.run(") &&
              has(review, "human_verdict") && !has(review, "passed") &&
              !has(request, "instructions") && !has(request, "case[\"expected\"]") &&
              has(read(dir + "visual_gallery.py"), "visual_pixels.render("),
          "keep visual review independent of expected data and replay the recorded commands");
}

} // namespace framework_checks
