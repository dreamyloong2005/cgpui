#pragma once

#include "../framework_fixes_checks.hpp"
#include "position_text_ink_checks.hpp"

namespace framework_checks {

inline void check_flex_position_checks() {
  check_flex_position_text_ink();
  check_limits({
    {"scripts/dev/flex_wpt_support/position_outer.py", 90},
    {"scripts/dev/flex_wpt_support/position_legacy.py", 72},
    {"src/ui/flex_css_legacy.cpp", 80},
    {"src/ui/element_flex_legacy_internal.hpp", 15},
    {"src/ui/element_flex_legacy.cpp", 30},
    {"tests/ui/flex_legacy_test.cpp", 90},
    {"scripts/dev/flex_wpt_support/position_history.py", 110},
    {"scripts/dev/flex_wpt_support/position_content.py", 55},
    {"scripts/dev/flex_wpt_support/position_offscreen.py", 90},
    {"scripts/dev/flex_wpt_support/position_ink.py", 50},
    {"scripts/dev/flex_wpt_support/position_ink_source.py", 55},
    {"scripts/dev/flex_wpt_support/position_ink_draw.py", 65},
    {"scripts/dev/flex_wpt_support/position_ink_pixels.py", 70},
    {"tests/ui/flex_wpt_position.hpp", 75},
    {"tests/ui/flex_wpt_position_draw.hpp", 55},
    {"tests/ci/flex_wpt_position_ink_test.py", 100},
    {"tests/ci/flex_wpt_position_content_test.py", 95},
    {"tests/ui/flex_absolute_cases.hpp", 75},
    {"src/ui/element_flex_static.cpp", 80},
    {"src/ui/element_flex_static_internal.hpp", 18},
  });
  const auto outer = read("scripts/dev/flex_wpt_support/position_outer.py");
  const auto source = read("scripts/dev/flex_wpt_support/position_ink_source.py");
  const auto compare = read("scripts/dev/flex_wpt_support/position_ink.py");
  const auto native = read("tests/ui/flex_wpt_position.hpp");
  const auto draw = read("tests/ui/flex_wpt_position_draw.hpp");
  require(has(source, "relayout_requests.requests(case, request)") && !has(source, "expected") &&
              !has(source, "position_controls") && has(compare, "position_pixels.compare(case, frames)") &&
              has(compare, "position_ink_pixels.compare(") && has(compare, "case[\"position_controls\"]") &&
              has(read("scripts/dev/flex_wpt_support/evaluate.py"), "position.compare_paint(") &&
              has(read("tests/ui/flex_wpt_test.cpp"), "flex_wpt::position_query(") &&
              has(native, "update_node(") && has(native, "tree->paint(list)") && has(native, "list.commands()") &&
              has(draw, "cmd.metadata.opacity") && has(draw, "cmd.rounded_rect") && has(draw, "cmd.solid_rect"),
          "position tests require the actual layered native paint as well as independent geometry");
  require(has(read("src/ui/flex_css_style.cpp"), "legacy_style(*block, out)") &&
              has(read("src/ui/element_flex_measure.cpp"), "use_legacy_item(item.props)") &&
              !has(read("src/ui/flex_css_legacy.cpp"), "child.layout("),
          "legacy declaration parsing and per-parent item projection belong to separate modules");
  const auto positioned = read("src/ui/element_flex_absolute.cpp");
  require(has(outer, "relative_container=True") && has(outer, "_frames(target, props)") &&
              !has(outer, "protocol") && !has(outer, "getBoundingClientRect") &&
              has(positioned, "static_margin_start(") && !has(positioned, "float anchor("),
          "keep the outer containing block, static alignment and authored references independent");
}

} // namespace framework_checks
