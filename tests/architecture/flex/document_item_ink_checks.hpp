#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_document_item_ink() {
  check_limits({
    {"tests/architecture/flex/document_item_ink_checks.hpp", 50},
    {"scripts/dev/flex_wpt_support/document_item_ink.py", 50},
    {"scripts/dev/flex_wpt_support/document_item_ink_source.py", 60},
    {"scripts/dev/flex_wpt_support/document_item_ink_checks.py", 90},
    {"scripts/dev/flex_wpt_support/document_item_ink_control.py", 60},
    {"scripts/dev/flex_wpt_support/document_item_ink_text.py", 50},
    {"tests/ui/flex_wpt_document_item_ink.hpp", 90},
    {"tests/ui/flex_wpt_document_item_columns.hpp", 55},
    {"tests/ui/flex_wpt_document_item_controls.hpp", 110},
    {"tests/ci/flex_wpt_document_item_ink_test.py", 115},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto source = read(dir + "document_item_ink_source.py");
  const auto compare = read(dir + "document_item_ink.py");
  const auto check = read(dir + "document_item_ink_checks.py");
  const auto columns = read("tests/ui/flex_wpt_document_item_columns.hpp");
  const auto draw = read("tests/ui/flex_wpt_document_item_ink.hpp");
  const auto widgets = read("tests/ui/flex_wpt_document_item_controls.hpp");
  require(has(source, "document_item") && !has(source, "control_colors") && !has(source, "expected") &&
              has(draw, "read_node(") && has(draw, "tree->paint(list)") && has(draw, "glyph.key.byte_offset") &&
              has(columns, "layout.wrap(") && has(columns, "grid_wpt::draw_label(") &&
              has(widgets, "grid_wpt::paint_glyphs(") && has(widgets, "editor.grid_baseline(") &&
              has(widgets, "draw.clip_rect") && has(widgets, "image.asset.id"),
          "paint each native document separately, including column runs, input glyphs and empty frame clips");
  require(has(compare, "compare_boxes(case, frames)") && has(compare, "visual_pixels.render(") &&
              has(compare, "document_item_ink_control.place(") && has(compare, "match=actual == target") &&
              has(check, "value_baseline=value") && has(check, "report[\"glyph_runs\"] != words") &&
              !has(read(dir + "document_item_ink_control.py"), "protocol"),
          "require both document geometry and ink while retaining actual editor text and caret positions");
}

} // namespace framework_checks
