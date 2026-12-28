#pragma once

#include "fragment_nested_checks.hpp"
#include "fragment_context_checks.hpp"

namespace framework_checks {

inline void check_flex_fragment_rows() {
  check_flex_fragment_nested();
  check_flex_fragment_context();
  check_limits({
    {"src/ui/element_flex_break_rows_internal.hpp", 20},
    {"src/ui/element_flex_break_rows.cpp", 60},
    {"src/ui/element_flex_fragment_rows_internal.hpp", 20},
    {"src/ui/element_flex_fragment_rows.cpp", 110},
    {"tests/ui/flex_fragment_inside_rows.hpp", 90},
    {"tests/ui/flex_fragment_inside_rows_deep.hpp", 85},
    {"tests/ui/flex_fragment_reorder.hpp", 70},
    {"tests/architecture/flex/fragment_rows_checks.hpp", 40},
  });
  const auto lines = read("src/ui/element_flex_break_rows.cpp");
  const auto pager = read("src/ui/element_flex_fragment_rows.cpp");
  const auto paint = read("src/ui/element_flex_fragment_parallel.cpp");
  const auto bands = read("src/ui/element_flex_break_bands.cpp");
  require(has(bands, "use_legacy_item(") && has(bands, "rank <= *previous") &&
              !has(bands, "item.node->") &&
              has(read("tests/ui/flex_fragment_test.cpp"), "flex_fragment_checks::reorder()"),
          "reject stale fragment order using live identities, including legacy ordering");
  require(has(read("src/ui/element_flex_breaks.cpp"), "flex_detail::project_rows(") &&
              has(lines, "first_on_line") && has(lines, "merge_inside(item.points") &&
              has(lines, "groups.sources[") && !has(lines, "layout_bounds(") &&
              has(read("src/ui/element_flex_fragment_flow.cpp"), "flex_detail::fragment_rows(") &&
              has(pager, "split_fragments(") && has(pager, "run.first_page") && !has(pager, "PaintList") &&
              has(paint, "run.first_offset") && has(paint, "run.first_page") &&
              has(read("tests/ui/flex_fragment_paint_test.cpp"), "inside_rows()"),
          "derive wrapped item flows from native line slots; compose the resulting page offsets in paint");
}

} // namespace framework_checks
