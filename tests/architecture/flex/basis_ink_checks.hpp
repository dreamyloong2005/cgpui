#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_basis_ink() {
  check_limits({
    {"tests/architecture/flex/basis_ink_checks.hpp", 40},
    {"tests/ui/flex_wpt_basis_ink.hpp", 50},
    {"scripts/dev/flex_wpt_support/reference_content_ink.py", 45},
    {"scripts/dev/flex_wpt_support/basis_ink.py", 55},
    {"scripts/dev/flex_wpt_support/basis_ink_source.py", 35},
    {"scripts/dev/flex_wpt_support/basis_ink_stream.py", 80},
    {"scripts/dev/flex_wpt_support/basis_ink_control.py", 50},
    {"tests/ci/flex_wpt_basis_ink_test.py", 90},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto host = read("tests/ui/flex_wpt_basis_ink.hpp");
  const auto input = read(dir + "basis_ink_source.py");
  const auto target = read(dir + "basis_ink_control.py");
  const auto ink = read(dir + "basis_ink.py");
  const auto writing = read(dir + "reference_writing_blocks.py");
  require(has(writing, "subjects.append(brushes(host))") && has(writing, "controls.append(brushes(control))") &&
              has(writing, "basis_controls=controls"),
          "paint both three-level writing-mode trees with their respective CSS brushes");
  require(has(host, "tree->layout(input)") && has(host, "tree->paint(list)") &&
              has(host, "words(list,") && has(host, "figure_commands(") &&
              has(input, "panel basis ") && !has(input, "basis_controls") &&
              !has(input, "expected") && !has(host, "expected"),
          "content basis paint must use the source tree, not control coordinates");
  require(has(ink, "compare_boxes(case, frames)") && has(ink, "basis_ink_stream.observe(") &&
              has(ink, "basis_ink_control.compose(") && has(ink, "native == control") &&
              has(ink, "_same(images, canvases)") && has(ink, "_same(letters, glyphs)") &&
              has(target, "_glyphs(") && !has(target, "protocol") && !has(target, "basis_ink_stream"),
          "retain intrinsic geometry and independently compare canvas, overflow and Ahem ink");
}

} // namespace framework_checks
