#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_manual() {
  check_limits({
    {"scripts/dev/flex_wpt_support/manual_hover.py", 115},
    {"scripts/dev/flex_wpt_support/manual_animation.py", 75},
    {"scripts/dev/flex_wpt_support/manual_review.py", 90},
    {"scripts/dev/flex_wpt_support/manual_trace.py", 75},
    {"scripts/dev/flex_wpt_support/manual_player.py", 80},
    {"scripts/dev/flex_wpt_support/manual_gallery.py", 95},
    {"tests/ui/flex_wpt_manual.hpp", 100},
    {"tests/ui/flex_wpt_manual_ink.hpp", 70},
    {"tests/ui/flex_wpt_manual_label_cases.hpp", 65},
    {"tests/ui/flex_wpt_manual_timeline.hpp", 70},
    {"tests/ci/flex_wpt_manual_test.py", 105},
    {"tests/ci/flex_wpt_manual_page_test.py", 90},
    {"scripts/dev/flex_wpt_support/review_binding.py", 55},
    {"scripts/dev/flex_wpt_support/review_packets.py", 85},
    {"scripts/dev/flex_wpt_support/review_form.py", 75},
    {"tests/ci/flex_wpt_review_binding_test.py", 110},
    {"tests/ui/flex_fragment_overflow.hpp", 55},
    {"tests/ui/flex_fragment_breaks.hpp", 55},
    {"tests/ui/flex_wpt_manual_page.hpp", 90},
    {"tests/ui/flex_wpt_manual_fragment.hpp", 80},
    {"include/cgpui/ui/detail/flex_fragment_slots.hpp", 25},
    {"src/ui/element_flex_breaks.cpp", 110},
    {"include/cgpui/ui/flex_breaks.hpp", 35},
    {"include/cgpui/ui/flex_fragment_flow.hpp", 40},
    {"src/ui/element_flex_breaks_internal.hpp", 25},
    {"src/ui/element_flex_break_bands_internal.hpp", 25},
    {"src/ui/element_flex_break_bands.cpp", 85},
    {"tests/ui/flex_fragment_nested.hpp", 95},
    {"src/ui/element_flex_break_projection.cpp", 65},
    {"src/ui/element_flex_fragment_split_internal.hpp", 20},
    {"src/ui/element_flex_fragment_flow.cpp", 75},
    {"tests/ui/flex_fragment_parallel.hpp", 85},
    {"tests/ui/flex_fragment_parallel_axes.hpp", 75},
    {"tests/ui/flex_fragment_slot_cases.hpp", 85},
    {"tests/ui/flex_alignment_right.hpp", 55},
    {"tests/ui/flex_intrinsic_matrix_cases.hpp", 75},
    {"tests/ui/flex_wpt_manual_page_text.hpp", 60},
    {"scripts/dev/flex_wpt_support/manual_page_source.py", 100},
    {"scripts/dev/flex_wpt_support/manual_page_case.py", 60},
    {"scripts/dev/flex_wpt_support/manual_page_pixels.py", 105},
    {"scripts/dev/flex_wpt_support/manual_pages.py", 85},
    {"scripts/dev/flex_wpt_support/manual_page_gallery.py", 100},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto native = read("tests/ui/flex_wpt_manual.hpp");
  const auto timeline = read("tests/ui/flex_wpt_manual_timeline.hpp");
  const auto labels = read("tests/ui/flex_wpt_manual_ink.hpp");
  require(has(native, "manual_detail::decorate(in, nodes)") &&
              has(native, "row_ink::draw(paint, *label.item, label.box, label.color)") &&
              has(labels, "ink(text)") && !has(labels, "paint_label") &&
              has(read("tests/ui/flex_wpt_host_test.cpp"), "manual_checks::margin_and_order()"),
          "manual labels must follow live flex border boxes without reapplying margins");
  const auto trace = read(dir + "manual_trace.py");
  const auto pages = read("tests/ui/flex_wpt_manual_page.hpp");
  const auto cuts = read("src/ui/element_flex_breaks.cpp");
  const auto bands = read("src/ui/element_flex_break_bands.cpp");
  require(has(cuts, "flex_detail::break_bands(") && has(bands, "source.find(item.node)") &&
              has(bands, "break_bands(*nested, horizontal, host, slots)") &&
              has(bands, "inner->bands.front().before") && has(bands, "inner->bands.back().after") &&
              !has(bands, "layout_bounds()") && !has(bands, "set_grid_placement(") &&
              has(read("tests/ui/flex_fragment_test.cpp"), "flex_fragment_checks::nested_flow()"),
          "nested item edges propagate by fragmentainer axis without mutating computed styles");
  const auto flow = read("src/ui/element_flex_fragment_flow.cpp");
  require(has(flow, "plan->columns") && has(flow, "flex_detail::split_fragments(") &&
              has(cuts, "run.children.push_back(") && has(cuts, "flex_detail::project_breaks(") &&
              has(read("src/ui/element_flex_fragment_extent.cpp"), "flex->children()[i]") &&
              has(read("tests/ui/flex_fragment_test.cpp"), "flex_fragment_checks::parallel()") &&
              !has(read("include/cgpui/ui/flex_fragment_flow.hpp"), "_internal.hpp"),
          "parallel lines must keep independent children, overflow and cuts");
  const auto packets = read(dir + "review_packets.py");
  const auto binding = read(dir + "review_binding.py");
  require(has(packets, "manual_pages.capture(") && has(packets, "manual_review.capture(") &&
              has(packets, "visual_review.capture(") && has(packets, "sha256(target.read_bytes())") &&
              has(packets, "provenance.workspace()") && !has(packets, "verdict=") &&
              has(binding, "expected = sheet(checks, stamp)") && has(binding, "reviewer.strip()") &&
              !has(binding, "protocol.run(") && has(read("scripts/dev/flex_wpt.py"), "args.verdicts and stable"),
          "bind explicit human decisions to fresh same-input evidence, outside native commands");
  require(has(read("src/ui/element_flex_css.cpp"), "a.props.order < b.props.order") &&
              has(read("src/ui/element_flex_place.cpp"), "ctx.fragments->items.push_back(") &&
              has(bands, "item.first_on_line") && has(cuts, "bands.back().after") &&
              has(bands, "grid_detail::effective_break(") && !has(cuts, "node->layout_bounds()") &&
              has(read("src/ui/element_flex_fragment_extent.cpp"), "first_item_end") &&
              has(read("tests/ui/flex_fragment_test.cpp"), "flex_fragment_checks::last_break(true)") &&
              has(read("tests/ui/flex_fragment_breaks.hpp"), "root.fragment_breaks()") &&
              has(read("tests/ui/flex_fragment_test.cpp"), "flex_fragment_checks::mixed_alignment()"),
          "defer non-fitting first fragments natively and propagate breaks in layout order");
  require(has(native, "manual_detail::page(in)") && has(pages, "parse_grid_placement(") &&
              has(pages, "flex_fragments(root,") && has(pages, "flex_fragment_flow(root,") &&
              has(pages, "root.paint(list)") && has(pages, "flow.runs.size() != 1") &&
              has(pages, "paint_bands(list, root,") &&
              has(read("tests/ui/flex_wpt_manual_fragment.hpp"), "cgpui::paint_flex_fragment(") &&
              has(read("tests/ui/flex_wpt_manual_fragment.hpp"), "cmd.clip_rect") &&
              has(pages, "root.fragment_breaks()") && !has(pages, "opportunities(") &&
              has(bands, "GridBreak::force") && has(cuts, "FlexElement::fragment_breaks(") &&
              has(read("tests/ui/flex_fragment_test.cpp"), "flex_fragment_checks::overflow(true)") &&
              has(read(dir + "manual_pages.py"), "protocol.run(") &&
              has(read(dir + "manual_page_gallery.py"), "manual_page_pixels.decode("),
          "page evidence must use native breaks, layout and paint, including overflowing items");
  require(has(read("tests/ui/flex_wpt_test.cpp"), "flex_wpt::manual_query(") &&
              has(native, "tree->hit_test(") && has(native, "tree->layout(input)") &&
              has(native, "tree->paint(paint)") && has(native, "node.set_flex_item(") &&
              has(native, "node.set_box_style(style)") && has(timeline, "interpolate_flex_css("),
          "sample real flex and content mutations on a live, hit-tested native tree");
  require(!has(trace, "case[\"review\"]") && !has(trace, "case[\"controls\"]") && has(trace, "visual_pixels.render(") &&
              has(read(dir + "manual_review.py"), "protocol.run(") &&
              has(read(dir + "manual_gallery.py"), "human_verdict") &&
              !has(read(dir + "manual_player.py"), "human_verdict"),
          "keep hover controls and human review out of the measured timeline");
}

} // namespace framework_checks
