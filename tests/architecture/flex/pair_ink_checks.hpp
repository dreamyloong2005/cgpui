#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_pair_ink() {
  check_limits({
    {"tests/architecture/flex/pair_ink_checks.hpp", 45},
    {"tests/ui/flex_wpt_pair_ink.hpp", 75},
    {"tests/ci/flex_wpt_pair_ink_test.py", 110},
    {"scripts/dev/flex_wpt_support/pair_ink.py", 85},
    {"scripts/dev/flex_wpt_support/pair_ink_source.py", 95},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto input = read(dir + "pair_ink_source.py");
  const auto host = read("tests/ui/flex_wpt_pair_ink.hpp");
  const auto ink = read(dir + "pair_ink.py");
  require(has(input, "panel paired ") && has(input, "paint observed ") && has(input, "clip_word=True") &&
              has(read("tests/ui/flex_wpt_text.hpp"), "key == \"clip_word\" && value == 1") &&
              !has(input, "expected") && !has(input, "reference") && !has(host, "expected") &&
              has(read(dir + "panel_palette.py"), "pair_ink_source.requests(") &&
              has(host, "read_node(") && has(host, "update_node(") && has(host, "tree->layout(input)") &&
              has(host, "tree->place_layout(") && has(host, "tree->paint(list)") &&
              has(host, "self_label(list,") && has(host, "visual_detail::stream("),
          "retain and paint paired subject trees separately from fresh control trees");
  require(has(read(dir + "panel_ink.py"), "pair_ink.compare(") && has(ink, "compare_boxes(case, a + b)") &&
              has(ink, "flows_ink._observe(") && has(ink, "reference_pixels.raster(") &&
              has(ink, "visual_pixels.render(") && has(ink, "match=pixels == target") &&
              has(read(dir + "visual_pixels.py"), "n == len(word) and word[index] == \" \" and mask == b\"\\0\""),
          "require both native paired masks and the original bounds and text comparisons");
}

} // namespace framework_checks
