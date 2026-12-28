#pragma once

#include "../framework_fixes_checks.hpp"
#include "document_item_ink_checks.hpp"

namespace framework_checks {

inline void check_flex_document_items() {
  check_flex_document_item_ink();
  check_limits({
    {"scripts/dev/flex_wpt_support/flow_documents.py", 85},
    {"scripts/dev/flex_wpt_support/flow_root_node.py", 65},
    {"scripts/dev/flex_wpt_support/flow_iframe_item.py", 65},
    {"scripts/dev/flex_wpt_support/flow_columns_item.py", 95},
    {"scripts/dev/flex_wpt_support/flow_inline_document.py", 105},
    {"scripts/dev/flex_wpt_support/flow_inline_resize.py", 90},
    {"scripts/dev/flex_wpt_support/flow_button_percent.py", 85},
    {"scripts/dev/flex_wpt_support/flow_quirks_body.py", 85},
    {"tests/ui/flex_wpt_text_columns.hpp", 45},
    {"tests/ui/flex_wpt_inline_text.hpp", 65},
    {"tests/ui/flex_wpt_run_font.hpp", 55},
    {"tests/ui/flex_wpt_button_percent.hpp", 35},
    {"tests/ui/flex_wpt_form_wrappers.hpp", 40},
    {"tests/ui/flex_nested_text_cases.hpp", 45},
    {"tests/ui/flex_text_wrap_cases.hpp", 90},
    {"tests/ui/flex_text_fit_cases.hpp", 95},
    {"tests/ui/flex_pre_cases.hpp", 90},
    {"tests/ui/flex_text_join_cases.hpp", 75},
    {"tests/ui/flex_text_transfer_cases.hpp", 75},
    {"src/ui/element_flex_pre_internal.hpp", 20},
    {"src/ui/element_flex_pre.cpp", 80},
    {"src/ui/element_flex_words_internal.hpp", 25},
    {"src/ui/element_flex_words.cpp", 110},
    {"src/ui/element_flex_text_breaks_internal.hpp", 25},
    {"src/ui/element_flex_text_breaks.cpp", 45},
    {"tests/ci/flex_wpt_document_items_test.py", 90},
    {"tests/ci/flex_wpt_document_line_test.py", 85},
  });
  const std::string dir = "scripts/dev/flex_wpt_support/";
  const auto words = read("src/ui/element_flex_words.cpp");
  const auto pre = read("src/ui/element_flex_pre.cpp");
  require(has(read("src/ui/element_flex_content.cpp"), "FlexElement::take_spaces(") &&
              has(read("tests/ui/flex_content_cases.hpp"), "text_joins()") &&
              has(read("tests/ui/flex_content_cases.hpp"), "mixed_space_joins()") &&
              has(read("tests/ui/flex_content_cases.hpp"), "moved_text()"),
          "Track suppressed whitespace in the Flex source sequence, not the renderer");
  require(has(words, "preformatted_text(label, scale)") && has(words, "preformatted_text(*this, list.scale()") &&
              has(pre, "paint->fill_text(") && !has(pre, "flex_wpt") &&
              has(read("tests/ui/flex_content_cases.hpp"), "pre_lines()") &&
              !has(read("include/cgpui/ui/element_layout_nodes.hpp"), "element_flex_pre_internal"),
          "Keep CSS pre measurement and painting together, separate from ordinary label wrapping");
  require(has(words, "AnonymousText::layout(") && has(words, "AnonymousText::paint(") &&
              has(words, "m.grapheme_columns") && !has(words, "flex_wpt") &&
              has(read("tests/ui/flex_content_cases.hpp"), "word_lines()") &&
              has(words, "AnonymousText::grid_min_content_width(") &&
              has(words, "breaks.before(c)") && has(read("src/ui/element_flex_text_breaks.cpp"), "script_runs") &&
              has(read("tests/ui/flex_content_cases.hpp"), "text_fit()") &&
              !has(read("include/cgpui/ui/element_layout_nodes.hpp"), "element_flex_words_internal"),
          "fit and paint anonymous lines in a private Flex text module");
  const auto columns = read("tests/ui/flex_wpt_text_columns.hpp");
  require(has(columns, "line.wrap(") && !has(columns, "expected") &&
              has(read(dir + "flow_iframe_item.py"), "svg_no_ratio=True") &&
              has(read(dir + "flow_root_node.py"), "text_anonymous=True") &&
              has(read(dir + "flows.py"), "flow_documents.collect("),
          "Keep multicol measurements native, frame ratios absent, and document references independent");
  const auto text = read("tests/ui/flex_wpt_inline_text.hpp");
  require(has(text, "flex->block_baseline(") && has(text, "run->grid_baseline(") &&
              !has(text, "_internal.hpp") && !has(text, "expected") &&
              has(read("tests/ui/flex_wpt_relayout.hpp"), "update_run(owner, node, b.text)") &&
              has(read("tests/ui/flex_wpt_button_percent.hpp"), "std::make_unique<ButtonElement>") &&
              has(read(dir + "flow_inline_resize.py"), "before=[initial[0]]"),
          "Align real native line baselines, retain anonymous fonts and size HTML controls as actual buttons");
}

} // namespace framework_checks
