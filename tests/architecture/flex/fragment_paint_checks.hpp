#pragma once

#include "fragment_rows_checks.hpp"

namespace framework_checks {

inline void check_flex_fragment_paint() {
  check_flex_fragment_rows();
  check_limits({
    {"include/cgpui/ui/flex_fragment_paint.hpp", 25},
    {"src/ui/element_flex_fragment_page_internal.hpp", 30},
    {"src/ui/element_flex_fragment_paint.cpp", 85},
    {"src/ui/element_flex_fragment_parallel.cpp", 100},
    {"src/ui/element_flex_break_inside_internal.hpp", 25},
    {"src/ui/element_flex_break_inside.cpp", 85},
    {"tests/ui/flex_fragment_paint_test.cpp", 80},
    {"tests/ui/flex_fragment_paint_axes.hpp", 85},
    {"tests/ui/flex_fragment_inside.hpp", 85},
    {"tests/ui/flex_fragment_inside_axes.hpp", 90},
    {"tests/architecture/flex/fragment_paint_checks.hpp", 45},
  });
  const auto api = read("include/cgpui/ui/flex_fragment_paint.hpp");
  const auto paint = read("src/ui/element_flex_fragment_paint.cpp");
  const auto columns = read("src/ui/element_flex_fragment_parallel.cpp");
  const auto nested = read("src/ui/element_flex_break_inside.cpp");
  require(has(nested, "grid_detail::avoid_inside(") && has(nested, "border_start") &&
              has(read("src/ui/element_flex_breaks.cpp"), "flex_detail::merge_inside(") &&
              has(read("tests/ui/flex_fragment_paint_test.cpp"), "inside_row()") &&
              has(read("tests/ui/flex_fragment_paint_test.cpp"), "inside_axes()") &&
              has(read("tests/ui/flex_fragment_paint_test.cpp"), "inside_column()"),
          "apply nested break opportunities to their own flow before pagination");
  require(has(api, "paint_flex_fragment(") && !has(api, "_internal.hpp") &&
              has(paint, "flex_fragment_flow(") && has(paint, "root.paint(list)") &&
              has(paint, "list.push_clip(") && has(paint, "AffineTransform::translation(") &&
              !has(paint, "offset_layout(") && !has(columns, "offset_layout("),
          "map real CSS fragments to page coordinates without changing the layout tree");
  require(has(columns, "paint_ordered_children(") && has(columns, "layers.after(") &&
              has(columns, "run.children") && has(columns, "child->paint(list)") &&
              has(read("tests/ui/flex_fragment_paint_test.cpp"), "vertical_ink()") &&
              has(read("tests/ui/mcpp.toml"), "flex_fragment_paint_test.cpp"),
          "keep the normal stacking order and the owning column of each promoted layer");
}

} // namespace framework_checks
