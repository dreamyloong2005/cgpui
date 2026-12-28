#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_writing_ink() {
  check_limits({
    {"tests/architecture/flex/writing_ink_checks.hpp", 42},
    {"tests/ui/flex_wpt_writing_ink.hpp", 105},
    {"scripts/dev/flex_wpt_support/writing_ink_source.py", 55},
    {"scripts/dev/flex_wpt_support/writing_ink_control.py", 55},
    {"scripts/dev/flex_wpt_support/writing_ink.py", 55},
    {"tests/ci/flex_wpt_writing_ink_test.py", 90},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto native = read("tests/ui/flex_wpt_writing_ink.hpp");
  const auto requests = read(dir + "writing_ink_source.py");
  const auto controls = read(dir + "writing_ink_control.py");
  const auto compare = read(dir + "writing_ink.py");
  require(has(native, "tree.paint(boxes)") && has(native, "words.place(") &&
              has(native, "node.grid_placement()") && has(native, "G::sideways_lr") &&
              has(native, "visual_detail::stream(out, glyphs)") && !has(native, "expected") &&
              has(requests, "panel writing ") && !has(requests, "expected") && !has(requests, "writing_controls"),
          "writing panels must expose native placed boxes and a separate Ahem layer");
  require(has(controls, "glyphs(item, frame)") && !has(controls, "protocol") &&
              has(compare, "compare_boxes(case, frames)") && has(compare, "writing_ink_control.layers(") &&
              has(compare, "ahem=hashes[1]") && has(compare, "match=all("),
          "compare writing panel geometry, native boxes, Ahem and composite independently");
}

} // namespace framework_checks
