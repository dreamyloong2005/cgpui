#pragma once

#include "../framework_fixes_checks.hpp"
#include "overflow_ink_checks.hpp"

namespace framework_checks {

inline void check_flex_overflow() {
  check_flex_overflow_ink();
  check_limits({
    {"scripts/dev/flex_wpt_support/flow_overflow.py", 50},
    {"scripts/dev/flex_wpt_support/flow_overflow_source.py", 80},
    {"scripts/dev/flex_wpt_support/flow_overflow_boxes.py", 75},
    {"scripts/dev/flex_wpt_support/flow_overflow_area.py", 90},
    {"scripts/dev/flex_wpt_support/flow_overflow_auto.py", 105},
    {"scripts/dev/flex_wpt_support/flow_overflow_controls.py", 80},
    {"scripts/dev/flex_wpt_support/flow_overflow_dynamic.py", 70},
    {"tests/ui/flex_wpt_scroll_overlay.hpp", 50},
    {"scripts/dev/flex_wpt_support/scroll_overlay_ink.py", 75},
    {"tests/ci/flex_wpt_scroll_overlay_ink_test.py", 80},
    {"tests/ci/flex_wpt_overflow_test.py", 110},
    {"tests/ui/flex_scroll_overflow_cases.hpp", 45},
    {"tests/ui/flex_scroll_alignment_cases.hpp", 80},
    {"src/ui/element_flex_alignment_internal.hpp", 20},
    {"src/ui/element_flex_alignment.cpp", 50},
    {"tests/ui/flex_wpt_blank_lines.hpp", 30},
  });
  const std::string dir = "scripts/dev/flex_wpt_support/";
  const auto native = read("tests/ui/flex_wpt_scroll.hpp");
  const auto overlay = read("tests/ui/flex_wpt_scroll_overlay.hpp");
  const auto compare = read(dir + "scroll_overlay_ink.py");
  require(has(overlay, "tree.paint(list)") && has(overlay, "flex_scroll_metrics(host)") &&
              has(native, "scroll_detail::capture(") && has(read("tests/ui/flex_wpt_position_history.hpp"),
                  "scroll_detail::overlay(") && !has(overlay, "expected") &&
              has(compare, "compare_metrics(case,") && has(compare, "visual_pixels.render(viewport, target)") &&
              !has(read(dir + "geometry_scroll.py"), "scroll_control"),
          "use actual scroll ranges with a shared overlay host and independently placed controls");
  const auto align = read("src/ui/element_flex_alignment.cpp");
  const auto place = read("src/ui/element_flex_place.cpp");
  require(has(align, "p.scrollable_x : p.scrollable_y") && has(align, "axis.flow_reversed") &&
              has(place, "content_distribution(root, ctx.style.justify_content") &&
              has(place, "content_distribution(root, align, remaining") &&
              has(read("tests/ui/flex_scroll_test.cpp"), "scroll_cases::safe_distribution()"),
          "resolve scrolling content safety independently of item and static position alignment");
  require(has(read(dir + "evaluate.py"), "flow_overflow.collect(") &&
              has(read(dir + "flow_overflow_source.py"), "local_pair(") &&
              has(native, "update_node(in, *tree") && has(native, "m->min_offset.x") &&
              has(native, "m->max_offset.y") && has(read("tests/ui/flex_wpt_text.hpp"), "blank_lines(") &&
              has(read("tests/ui/flex_scroll_test.cpp"), "scroll_cases::relative_overflow()"),
          "measure signed overflow on the live tree and keep independent native regressions");
  for (const std::string suffix : {"", "_source", "_boxes", "_area", "_auto", "_controls", "_dynamic"}) {
    const auto source = read(dir + "flow_overflow" + suffix + ".py");
    require(!has(source, "getBoundingClientRect") && !has(source, "subprocess") && !has(source, "evaluate("),
            "overflow controls cannot take geometry from a browser or run upstream script");
  }
}

} // namespace framework_checks
