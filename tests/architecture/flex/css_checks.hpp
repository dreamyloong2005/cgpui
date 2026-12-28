#pragma once

#include "../framework_fixes_checks.hpp"
#include "css_values_checks.hpp"

namespace framework_checks {

inline void check_flex_css() {
  check_flex_css_values();
  check_limits({
    {"include/cgpui/ui/flex_css.hpp", 60},
    {"include/cgpui/ui/flex_css_animation.hpp", 40},
    {"include/cgpui/ui/flex_scroll.hpp", 35},
    {"src/ui/element_flex_scroll.cpp", 135},
    {"tests/ui/flex_scroll_test.cpp", 135},
    {"tests/ui/flex_wpt_scroll.hpp", 55},
    {"tests/ui/flex_wpt_first_letter.hpp", 40},
    {"tests/ui/flex_wpt_inline_line.hpp", 65},
    {"scripts/dev/flex_wpt_support/geometry_inline_line.py", 65},
    {"scripts/dev/flex_wpt_support/geometry_first_letter.py", 115},
    {"src/ui/flex_css.cpp", 125},
    {"src/ui/flex_css_internal.hpp", 85},
    {"src/ui/flex_css_fields.cpp", 95},
    {"src/ui/flex_css_parse.cpp", 120},
    {"src/ui/flex_css_properties.cpp", 90},
    {"src/ui/flex_css_alignment.cpp", 85},
    {"src/ui/flex_css_flexibility.cpp", 95},
    {"src/ui/flex_css_flow.cpp", 90},
    {"src/ui/flex_css_basis.cpp", 80},
    {"src/ui/flex_css_math.cpp", 75},
    {"src/ui/flex_css_style.cpp", 130},
    {"src/ui/flex_css_animation.cpp", 130},
    {"tests/ui/flex_css_test.cpp", 135},
    {"tests/ui/flex_css_animation_test.cpp", 60},
    {"tests/ui/flex_wpt_css.hpp", 115},
    {"tests/ui/flex_wpt_fields.hpp", 155},
    {"tests/ui/flex_wpt_edges.hpp", 50},
    {"tests/ui/flex_wpt_forms.hpp", 110},
    {"tests/ui/flex_wpt_form_fields.hpp", 45},
    {"tests/ui/flex_wpt_flow_root.hpp", 40},
    {"tests/ui/flex_wpt_host_test.cpp", 90},
    {"tests/ui/flex_wpt_grid.hpp", 50},
    {"tests/ui/flex_wpt_hit.hpp", 40},
    {"tests/ui/flex_wpt_controls.hpp", 40},
    {"tests/ui/flex_wpt_long_text.hpp", 50},
    {"tests/ui/flex_wpt_sizes.hpp", 65},
    {"tests/ui/flex_wpt_text.hpp", 80},
    {"tests/ui/flex_wpt_relayout.hpp", 90},
    {"tests/ui/flex_wpt_relayout_test.cpp", 90},
    {"scripts/dev/flex_wpt_support/css_cases.py", 55},
    {"scripts/dev/flex_wpt_support/css_first_letter.py", 45},
    {"scripts/dev/flex_wpt_support/css_parsing.py", 120},
    {"scripts/dev/flex_wpt_support/css_computed.py", 100},
    {"scripts/dev/flex_wpt_support/css_animation.py", 110},
    {"scripts/dev/flex_wpt_support/css_records.py", 60},
    {"scripts/dev/flex_wpt_support/geometry.py", 155},
    {"scripts/dev/flex_wpt_support/geometry_document.py", 100},
    {"scripts/dev/flex_wpt_support/geometry_events.py", 145},
    {"scripts/dev/flex_wpt_support/geometry_forms.py", 75},
    {"scripts/dev/flex_wpt_support/geometry_observations.py", 115},
    {"scripts/dev/flex_wpt_support/geometry_programs.py", 100},
    {"scripts/dev/flex_wpt_support/geometry_replaced.py", 85},
    {"tests/ci/flex_wpt_geometry_controls_test.py", 100},
    {"tests/ci/flex_wpt_geometry_events_test.py", 110},
    {"tests/ci/flex_wpt_geometry_document_test.py", 105},
    {"scripts/dev/flex_wpt_support/geometry_groups.py", 65},
    {"scripts/dev/flex_wpt_support/geometry_scroll.py", 155},
    {"scripts/dev/flex_wpt_support/geometry_scroll_probe.py", 125},
    {"scripts/dev/flex_wpt_support/geometry_scroll_sources.py", 130},
    {"scripts/dev/flex_wpt_support/geometry_display.py", 40},
    {"scripts/dev/flex_wpt_support/geometry_hit.py", 130},
    {"scripts/dev/flex_wpt_support/geometry_assertions.py", 155},
    {"scripts/dev/flex_wpt_support/geometry_atoms.py", 100},
    {"scripts/dev/flex_wpt_support/geometry_grid.py", 45},
    {"scripts/dev/flex_wpt_support/geometry_hosts.py", 140},
    {"scripts/dev/flex_wpt_support/geometry_boxes.py", 155},
    {"scripts/dev/flex_wpt_support/geometry_dimensions.py", 80},
    {"scripts/dev/flex_wpt_support/geometry_changes.py", 155},
    {"scripts/dev/flex_wpt_support/geometry_generators.py", 155},
    {"scripts/dev/flex_wpt_support/geometry_nested.py", 125},
    {"scripts/dev/flex_wpt_support/geometry_phases.py", 120},
    {"scripts/dev/flex_wpt_support/geometry_pairs.py", 95},
    {"scripts/dev/flex_wpt_support/geometry_offsets.py", 155},
    {"scripts/dev/flex_wpt_support/geometry_relations.py", 105},
    {"scripts/dev/flex_wpt_support/geometry_source.py", 155},
    {"scripts/dev/flex_wpt_support/geometry_svg.py", 45},
    {"scripts/dev/flex_wpt_support/geometry_wrappers.py", 80},
    {"scripts/dev/flex_wpt_support/geometry_text.py", 120},
  });
  require(!has(read("include/cgpui/ui/flex_css.hpp"), "_internal.hpp") &&
              has(read("src/ui/flex_css_parse.cpp"), "grid_css::tokenize(") &&
              has(read("src/ui/flex_css_style.cpp"), "parse_flex_item(") &&
              has(read("src/ui/flex_css_style.cpp"), "parse_flex_style(") &&
              has(read("src/ui/flex_css_animation.cpp"), "interpolate_flex_css("),
          "Flex CSS must share native tokenization and expose typed values independently of WPT");
  const auto relayout = read("tests/ui/flex_wpt_relayout.hpp");
  const auto forms = read("tests/ui/flex_wpt_forms.hpp");
  require(has(forms, "cgpui::SliderElement") && has(forms, "cgpui::TextInputElement") &&
              has(forms, "std::make_unique<ButtonElement>") && !has(forms, "expected") &&
              has(relayout, "editor.model()->insert_text(") && has(relayout, "image.set_source(") &&
              has(read("tests/ui/flex_wpt_long_text.hpp"), "grid_anonymous_text(") &&
              has(read("tests/ui/flex_wpt_flow_root.hpp"), ".quirks_percentage_height=true") &&
              has(read("tests/ui/mcpp.toml"), "flex_wpt_host_test.cpp"),
          "Flex document hosts must exercise native controls, image loads, whitespace and percentage sizing");
  const auto scroll = read("tests/ui/flex_wpt_scroll.hpp");
  require(has(scroll, "flex_scroll_metrics(") && has(scroll, "tree->layout(") &&
              !has(scroll, "expected") && !has(scroll, "_internal.hpp") &&
              !has(read("include/cgpui/ui/flex_scroll.hpp"), "_internal.hpp") &&
              has(read("src/ui/element_flex_scroll.cpp"), "flex_detail::axes(") &&
              has(read("tests/ui/mcpp.toml"), "flex_scroll_test.cpp"),
          "CSSOM scroll queries must read native layout through the public measurement API");
  require(has(read("tests/ui/flex_wpt_grid.hpp"), "cgpui::parse_grid_template(") &&
              has(read("tests/ui/flex_wpt_fields.hpp"), "placement_mode(css.writing_mode)") &&
              has(read("tests/ui/flex_wpt_boxes.hpp"), "std::make_unique<GridElement>(") &&
              has(relayout, "grid->set_grid_template("),
          "Nested Grid WPT hosts must use native Grid layout and update live tracks");
  require(has(relayout, "tree->layout(initial)") && has(relayout, "update_node(in, *tree") &&
              has(relayout, "tree->layout(changed)") && !has(relayout, "expected") &&
              !has(read("tests/ui/flex_wpt_fields.hpp"), "expected") &&
              has(read("tests/ui/flex_wpt_hit.hpp"), "tree->hit_test(point)") &&
              has(read("tests/ui/flex_wpt_long_text.hpp"), "grid_wpt::measure_paint_label("),
          "WPT mutations must preserve a live tree and use the shared native text measurement");
}

} // namespace framework_checks
