#pragma once

#include "../framework_fixes_checks.hpp"
#include "normal_flow_checks.hpp"
#include "document_item_checks.hpp"
#include "multiline_checks.hpp"
#include "routes_checks.hpp"
#include "panel_checks.hpp"
#include "pair_ink_checks.hpp"
#include "gradient_checks.hpp"

namespace framework_checks {

inline void check_flex_adapters() {
  check_flex_normal_flow();
  check_flex_document_items();
  check_flex_multiline();
  check_flex_routes();
  check_flex_panel_ink();
  check_flex_pair_ink();
  check_flex_gradient_ink();
  check_limits({
    {"scripts/dev/flex_wpt_support/balance.py", 90},
    {"scripts/dev/flex_wpt_support/diagram_source.py", 60},
    {"scripts/dev/flex_wpt_support/diagram_ink.py", 50},
    {"tests/ci/flex_wpt_diagram_ink_test.py", 80},
    {"scripts/dev/flex_wpt_support/balance_source.py", 155},
    {"scripts/dev/flex_wpt_support/balance_boxes.py", 130},
    {"scripts/dev/flex_wpt_support/balance_reference.py", 115},
    {"scripts/dev/flex_wpt_support/crash.py", 65},
    {"scripts/dev/flex_wpt_support/crash_source.py", 150},
    {"scripts/dev/flex_wpt_support/crash_boxes.py", 105},
    {"scripts/dev/flex_wpt_support/crash_hosts.py", 90},
    {"tests/ui/flex_wpt_crash.hpp", 110},
    {"tests/ui/flex_wpt_crash_hosts.hpp", 45},
    {"scripts/dev/flex_wpt_support/gap.py", 100},
    {"scripts/dev/flex_wpt_support/gap_sections.py", 160},
    {"scripts/dev/flex_wpt_support/gap_blocks.py", 175},
    {"scripts/dev/flex_wpt_support/gap_reference.py", 115},
    {"scripts/dev/flex_wpt_support/gap_ink.py", 40},
    {"scripts/dev/flex_wpt_support/gap_ink_source.py", 40},
    {"scripts/dev/flex_wpt_support/gap_ink_control.py", 75},
    {"tests/ui/flex_wpt_panel_item.hpp", 45},
    {"tests/ci/flex_wpt_gap_ink_test.py", 90},
    {"scripts/dev/flex_wpt_support/flows.py", 110},
    {"scripts/dev/flex_wpt_support/flow_pair.py", 105},
    {"scripts/dev/flex_wpt_support/flow_pair_boxes.py", 85},
    {"scripts/dev/flex_wpt_support/flow_pair_blocks.py", 60},
    {"scripts/dev/flex_wpt_support/flow_pair_source.py", 85},
    {"tests/ci/flex_wpt_pair_test.py", 85},
    {"scripts/dev/flex_wpt_support/flows_scope.py", 45},
    {"scripts/dev/flex_wpt_support/flows_basis.py", 75},
    {"scripts/dev/flex_wpt_support/flows_inline.py", 135},
    {"tests/ui/flex_wpt_anonymous.hpp", 80},
    {"tests/ui/flex_wpt_generated.hpp", 70},
    {"scripts/dev/flex_wpt_support/flows_svg.py", 125},
    {"scripts/dev/flex_wpt_support/flows_svg_source.py", 105},
    {"scripts/dev/flex_wpt_support/flows_changes.py", 80},
    {"scripts/dev/flex_wpt_support/flows_source.py", 175},
    {"scripts/dev/flex_wpt_support/flows_labels.py", 125},
    {"scripts/dev/flex_wpt_support/flows_controls.py", 115},
    {"scripts/dev/flex_wpt_support/flows_baselines.py", 95},
    {"scripts/dev/flex_wpt_support/flows_rgb.py", 140},
    {"scripts/dev/flex_wpt_support/flows_ink_source.py", 90},
    {"scripts/dev/flex_wpt_support/flows_ink.py", 70},
    {"tests/ci/flex_wpt_flows_ink_test.py", 110},
    {"scripts/dev/flex_wpt_support/flows_ahem.py", 75},
    {"scripts/dev/flex_wpt_support/flows_fixed.py", 105},
    {"scripts/dev/flex_wpt_support/flows_matrix.py", 125},
    {"tests/ci/flex_wpt_balance_test.py", 165},
    {"tests/ci/flex_wpt_gap_test.py", 165},
    {"tests/ci/flex_wpt_crash_test.py", 100},
    {"tests/ci/flex_wpt_flows_test.py", 195},
    {"tests/ci/flex_wpt_flows_intrinsic_test.py", 120},
    {"tests/ci/flex_wpt_flows_inline_test.py", 100},
  });
  const std::string dir = "scripts/dev/flex_wpt_support/";
  const auto driver = read(dir + "evaluate.py");
  const auto transport = read(dir + "protocol.py");
  const auto flow_queries = read(dir + "flows_ink_source.py");
  const auto flow_images = read(dir + "flows_ink.py");
  require(has(flow_queries, "paint observed ") && has(flow_queries, "glyph_r=") &&
              !has(flow_queries, "expected") && !has(flow_queries, "reference") &&
              has(transport, "flows_ink_source.requests(") && has(driver, "flows_ink.compare(") &&
              has(flow_images, "square_commands.decode(") && has(flow_images, "square_bitmap.verify(") &&
              has(flow_images, "flows.compare(case, layouts)") && has(flow_images, "reference.compare(case, layouts)") &&
              has(flow_images, "reference_pixels.compare_ink(case, pixels)"),
          "validate nested flows with live paint and image identity in addition to their layout projection");
  const auto diagrams = read(dir + "diagram_source.py");
  const auto observed = read(dir + "diagram_ink.py");
  require(has(diagrams, "paint observed ") && !has(diagrams, "expected") && !has(diagrams, "reference") &&
              has(transport, "diagram_source.requests(") && has(driver, "diagram_ink.compare(") &&
              has(observed, "square_commands.decode(") && has(observed, "reference_pixels.compare_ink(") &&
              has(observed, "reference_pixels.compare(case, frames)"),
          "validate the observed diagram paint separately from the original layout projection");
  const auto gap_queries = read(dir + "gap_ink_source.py");
  const auto gap_images = read(dir + "gap_ink.py");
  require(has(gap_queries, "panel gap ") && !has(gap_queries, "expected") && !has(gap_queries, "control") &&
              has(gap_images, "gap.compare(case, frames)") && has(gap_images, "visual_pixels.render(view, stream)") &&
              !has(read(dir + "gap_ink_control.py"), "protocol") &&
              has(read("tests/ui/flex_wpt_panel_item.hpp"), "paint_label") &&
              has(read("tests/ui/flex_wpt_visual_ink.hpp"), "grid_wpt::sideways_text"),
          "use native label ink and independent margin controls for gap panels in both writing axes");
  for (const std::string name : {"balance", "gap", "crash", "flows"}) {
    const auto source = read(dir + name + ".py");
    require(has(driver, name + ".collect(") && has(driver, name + ".compare(") &&
                has(source, "def collect(") && has(source, "def compare(") &&
                !has(source, "subprocess") && !has(source, "getBoundingClientRect("),
            "WPT adapters must use the shared native transport: " + name);
  }
  require(!has(transport, "case[\"expected\"]") && !has(transport, "case[\"reference\"]") &&
              !has(read(dir + "balance_boxes.py"), "balance_reference") &&
              !has(read(dir + "flows_rgb.py"), "flows_fixed") &&
              !has(read(dir + "gap_sections.py"), "gap_reference"),
          "never feed WPT control geometry to the native test tree");
  const auto crash = read("tests/ui/flex_wpt_crash.hpp");
  const auto runs = read("tests/ui/flex_wpt_anonymous.hpp");
  const auto generated = read("tests/ui/flex_wpt_generated.hpp");
  require(has(generated, "owner.append_text(raw, cgpui::GridWhiteSpace::pre)") &&
              has(generated, "cgpui::flex_computed_value(") && !has(generated, "reference"),
          "blockify generated items and insert real whitespace before measuring the flex tree");
  require(has(read("tests/ui/flex_wpt_boxes.hpp"), "native_run(") && has(runs, "owner->append_text(") &&
              has(runs, "TextInputElement") && has(runs, "LabelElement"),
          "measure real anonymous runs, text controls and standalone labels");
  require(has(crash, "remove_child(") && has(crash, "program.erase()") &&
              has(crash, "tree.layout(input)") && has(crash, "append_text("),
          "execute crash operations on the original native tree");
  require(has(read(dir + "flows_baselines.py"), "measure_baseline=True") &&
              has(read(dir + "flows_source.py"), "grid_wpt_support.png import describe") &&
              has(read(dir + "gap_sections.py"), "measure_text=True"),
          "derive font probes and bitmap sizes independently of Flex layout");
}

} // namespace framework_checks
