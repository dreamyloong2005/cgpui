#pragma once
#include "../framework_fixes_checks.hpp"
#include "symbol_ink_checks.hpp"

namespace framework_checks {
inline void check_flex_replaced_ink() {
  check_flex_symbol_ink();
  check_limits({
    {"tests/architecture/flex/replaced_checks.hpp", 45},
    {"tests/ui/flex_wpt_replaced_ink.hpp", 80},
    {"scripts/dev/flex_wpt_support/replaced_ink_source.py", 40},
    {"scripts/dev/flex_wpt_support/replaced_ink_control.py", 45},
    {"scripts/dev/flex_wpt_support/replaced_ink.py", 65},
    {"scripts/dev/flex_wpt_support/replaced_styles.py", 85},
    {"tests/ci/flex_wpt_replaced_ink_test.py", 110},
    {"scripts/dev/flex_wpt_support/min_item_ink.py", 60},
    {"tests/ci/flex_wpt_min_item_ink_test.py", 80},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto host = read("tests/ui/flex_wpt_replaced_ink.hpp");
  const auto source = read(dir + "replaced_ink_source.py");
  const auto check = read(dir + "replaced_ink.py");
  const auto control = read(dir + "replaced_ink_control.py");
  const auto draws = read(dir + "flow_figure_draws.py");
  require(has(source, "paint observed ") && has(check, "min_item_ink.observe(") &&
              has(read(dir + "min_item_ink.py"), "clip = _clip(tokens)") &&
              has(read(dir + "min_item_ink.py"), "ink.extend(clipped(") &&
              has(control, "min(child[2], item[2]-2*edge)") && has(control, "panel.get(\"clip\")"),
          "derive the control padding edge independently of the observed overflow clip");
  require(has(source, "panel replaced ") && !has(source, "expected") && !has(source, "replaced_controls") &&
              has(read("tests/ui/flex_wpt_panel_dispatch.hpp"), "replaced_panel(in)") &&
              has(host, "tree->layout(input)") && has(host, "tree->paint(list)") &&
              has(host, "figure_commands(out, list, nodes)") && has(host, "node.grid_baseline(") &&
              has(host, "visual_detail::stream(") && !has(host, "replaced_controls"),
          "send only authored box inputs, extract their native textures and measure actual text baselines");
  require(has(check, "compare_boxes(case, frames)") && has(check, "controls.rectangles(fixed, expected)") &&
              has(check, "flow_figure_draws.observe(") && has(check, "visual_pixels.render(") &&
              has(draws, "bounds != box") && has(draws, "images.append(draw)") &&
              has(control, "x+w, y+h") && !has(control, "protocol") && !has(control, "layout_bounds"),
          "check the unrounded native content rect and compare snapped pixels against independent controls");
}

} // namespace framework_checks
