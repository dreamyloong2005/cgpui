#pragma once

#include "../framework_fixes_checks.hpp"
#include "sizing_ink_checks.hpp"

namespace framework_checks {

inline void check_flex_normal_flow() {
  check_sizing_ink();
  check_limits({
    {"src/ui/element_flex_clip_internal.hpp", 25},
    {"src/ui/element_flex_clip.cpp", 40},
    {"tests/ui/flex_overflow_edge_cases.hpp", 90},
    {"src/ui/element_flex_normal_flow.cpp", 130},
    {"src/ui/element_flex_normal_flow_internal.hpp", 40},
    {"src/ui/element_flex_block_margins.cpp", 45},
    {"tests/ui/flex_block_margin_cases.hpp", 70},
    {"tests/ui/flex_float_cases.hpp", 65},
    {"tests/ui/flex_intrinsic_base_cases.hpp", 50},
    {"tests/ui/flex_intrinsic_fit_cases.hpp", 70},
    {"tests/ui/flex_block_ratio_cases.hpp", 60},
    {"tests/ui/flex_ratio_suggestion_cases.hpp", 90},
    {"src/ui/element_flex_ratio_internal.hpp", 20},
    {"src/ui/element_flex_ratio_cross.cpp", 40},
    {"src/ui/element_flex_block_intrinsic.cpp", 70},
    {"src/ui/element_flex_block_intrinsic_internal.hpp", 20},
    {"scripts/dev/flex_wpt_support/flow_ratio.py", 105},
    {"scripts/dev/flex_wpt_support/flow_ratio_source.py", 95},
    {"tests/ci/flex_wpt_ratio_block_test.py", 75},
    {"scripts/dev/flex_wpt_support/flow_float.py", 100},
    {"scripts/dev/flex_wpt_support/flow_float_control.py", 100},
    {"scripts/dev/flex_wpt_support/flow_float_paint.py", 80},
    {"tests/ci/flex_wpt_float_test.py", 100},
    {"scripts/dev/flex_wpt_support/flow_margins_source.py", 110},
    {"scripts/dev/flex_wpt_support/flow_margins.py", 135},
    {"tests/ci/flex_wpt_margins_test.py", 85},
  });
  const auto block = read("src/ui/element_flex_block.cpp");
  require(has(block, "BlockClip::placed(") &&
              has(read("src/ui/element_style_nodes.cpp"), "flex_border_box_ = false") &&
              has(read("src/ui/element_style_nodes.cpp"), "BlockClip::descendants(") &&
              has(read("src/ui/element_style_paint.cpp"), "BlockClip::descendants(") &&
              has(read("src/ui/element_flex_paint.cpp"), "BlockClip::descendants(") &&
              has(read("src/ui/element_flex_node.cpp"), "BlockClip::descendants(") &&
              has(read("src/ui/element_flex_fragment_parallel.cpp"), "BlockClip::descendants(") &&
              has(read("tests/ui/flex_host_test.cpp"), "flex_overflow_edges::run()"),
          "use the CSS padding edge for both descendant paint and hits without changing legacy widgets");
  const auto flow = read("src/ui/element_flex_normal_flow.cpp");
  const auto adjoining = read("src/ui/element_flex_block_margins.cpp");
  require(has(block, "block_flow(block, available)") && has(block, "block_flow(*block, line)") &&
              has(flow, "join_margins(box, child)") && has(adjoining, "sides(box.margin, block)") &&
              has(adjoining, "AdjoiningMargins::adjustment(") &&
              has(read("tests/ui/flex_host_test.cpp"), "flex_block_margin_cases::run()"),
          "collapse sibling margins along the same logical direction in block measurement and placement");
  const auto intrinsic = read("src/ui/element_flex_intrinsic.cpp");
  require(has(intrinsic, "intrinsic_base(item, maximum)") && has(intrinsic, "size - base") &&
              has(read("tests/ui/flex_intrinsic_test.cpp"), "intrinsic_base_cases::run()"),
          "constrained flow bases belong to intrinsic measurement, not final flex resolution");
  require(has(intrinsic, "FlexBasisKind::fit_content && !b.function") &&
              has(read("tests/ui/flex_intrinsic_test.cpp"), "intrinsic_fit_cases::run()") &&
              has(read("tests/ui/flex_intrinsic_fit_cases.hpp"), "fit-content(25px)"),
          "isolate intrinsic fit-content keyword sizing from the explicit function argument");
  require(has(block, "flow.add(box, *child, basis") && has(block, "flow.add(box, *child, containing") &&
              has(flow, "BlockFlow::avoid_floats(") && has(flow, "item.clear_both") &&
              !has(read("src/ui/element_flex_place.cpp"), "clear_both") &&
              has(read("tests/ui/flex_intrinsic_test.cpp"), "float_cases::exclusion()"),
          "measure and place against the same float exclusions only in normal flow");
  const std::string dir = "scripts/dev/flex_wpt_support/";
  const auto sizes = read("src/ui/element_flex_block_box.cpp");
  const auto cross = read("src/ui/element_flex_ratio_cross.cpp");
  require(has(read("src/ui/element_flex_measure.cpp"), "!p.aspect_ratio->prefer_natural") &&
              has(read("src/ui/element_flex_ratio.cpp"), "transfer(c.low)") &&
              has(read("src/ui/element_flex_line_sizes.cpp"), "ratio_cross(item, ctx)") &&
              has(cross, "auto_minimum(") && has(cross, "block_content(") &&
              has(read("tests/ui/flex_intrinsic_test.cpp"), "ratio_suggestions::run()"),
          "distinguish sizing boxes and remeasure automatic ratio floors at the final flexed size");
  require(has(sizes, "ratio_width_floor(") && has(sizes, "block_line_size(") &&
              has(read("tests/ui/flex_intrinsic_test.cpp"), "ratio_cases::max_content()") &&
              has(read(dir + "flows.py"), "flow_ratio.collect(") &&
              !has(read(dir + "flow_ratio_source.py"), "expected="),
          "derive ratio contributions during native block sizing, not from the control");
  const auto margins = read(dir + "flow_margins.py");
  const auto script = read(dir + "flow_margins_source.py");
  require(has(margins, "local_pair(") && has(margins, "_calc_percent") &&
              has(margins, "all(map(int, edges))") && has(script, "marginBottom") &&
              !has(script, "getBoundingClientRect") && !has(margins, "getBoundingClientRect"),
          "compare independent table and ring controls, including all four used auto margins");
  const auto source = read(dir + "flow_float.py");
  const auto control = read(dir + "flow_float_control.py");
  require(has(read(dir + "flows.py"), "flow_float.collect(") && has(source, "local_pair(") &&
              has(source, "measure_text=True") && !has(source, "getBoundingClientRect") &&
              !has(control, "child_box(") && !has(control, "protocol") && !has(control, "subprocess") &&
              has(read(dir + "flow_float_paint.py"), "float_right="),
          "keep the independent block controls separate from native geometry and drawing requests");
}

} // namespace framework_checks
