#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_grid_alignment_syntax() {
  check_limits({
    {"tests/architecture/grid/alignment_syntax_checks.hpp", 45},
    {"src/ui/grid_css_alignment.cpp", 95},
    {"src/ui/grid_css_serialize_alignment.cpp", 75},
    {"src/ui/grid_css_baseline_internal.hpp", 15},
    {"src/ui/grid_css_baseline.cpp", 35},
    {"tests/ui/grid_css_baseline_position_test.cpp", 95},
    {"include/cgpui/ui/grid_justify_items.hpp", 25},
    {"src/ui/grid_css_legacy_internal.hpp", 15}, {"src/ui/grid_css_legacy.cpp", 95},
    {"tests/ui/grid_css_legacy_test.cpp", 105},
  });
  const auto alignment = read("src/ui/grid_css_alignment.cpp");
  require(has(read("src/ui/grid_css_baseline.cpp"), "GridContentBaseline baseline_position(") &&
              has(alignment, "baseline_position(") &&
              has(read("src/ui/grid_css_placement.cpp"), "baseline_position(") &&
              has(read("src/ui/grid_css_value_related.cpp"), "baseline_position(") &&
              has(read("tests/ui/mcpp.toml"), "grid_css_baseline_position_test.cpp"),
          "Grid placement, alignment, and CSSOM must share the baseline grammar");
  const auto legacy = read("src/ui/grid_css_legacy.cpp");
  require(has(read("include/cgpui/ui/grid_justify_items.hpp"), "struct GridJustifyItems") &&
              has(read("include/cgpui/ui/grid_template.hpp"), "computed_justify_items() const;") &&
              has(read("include/cgpui/ui/grid_css_context.hpp"), "GridJustifyItems inherited_justify_items") &&
              has(legacy, "GridTemplate::computed_justify_items()") &&
              has(legacy, "bool legacy_justify(") && has(legacy, "void resolve_legacy(") &&
              has(read("src/ui/grid_css.cpp"), "resolve_legacy(") &&
              has(alignment, "legacy_justify(") &&
              has(read("src/ui/grid_css_serialize.cpp"), "justify_items_text(") &&
              has(read("src/ui/element_builder_grid_alignment.cpp"), "legacy_justify_items = GridLegacy::none"),
          "legacy justify-items belongs to the Grid alignment cascade, not the item placement pass");
}

} // namespace framework_checks
