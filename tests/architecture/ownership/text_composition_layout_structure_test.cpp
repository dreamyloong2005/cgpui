#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
using Keys = std::initializer_list<const char*>;

void check(const std::string& path, int limit, Keys required, Keys forbidden = {}) {
  std::ifstream input(std::filesystem::path(CGPUI_SOURCE_ROOT) / path);
  const std::string text{std::istreambuf_iterator<char>(input), {}};
  if (text.empty() || std::ranges::count(text, '\n') + !text.ends_with('\n') > limit)
    throw std::runtime_error(path + " missing or oversized");
  for (auto key : required)
    if (!text.contains(key)) throw std::runtime_error(path + " missing " + key);
  for (auto key : forbidden)
    if (text.contains(key)) throw std::runtime_error(path + " must not contain " + key);
}
} // namespace

int main() try {
  check("include/cgpui/ui/text_composition_layout.hpp", 50,
        {"class TextCompositionLayout", "TextMeasurement measurement_", "TextWrapLayout layout_"},
        {"markdown/", "ui/paint.hpp", "ui/text_model.hpp", "internal.hpp", "measure_text("});
  check("src/ui/text_composition_layout.cpp", 65,
        {"text_composition_display(", "TextBidiWindow::resolve_display(", "wrap_text_measurement(",
         "TextCompositionLayout::start_rect(", "TextCompositionLayout::caret_rect("},
        {"markdown/", "text_bidi_internal", "commands_"});
  check("src/ui/text_composition_paint.cpp", 120,
        {"TextCompositionLayout::paint(", "text_range_line_rects(", "detail::layout_text_paint("},
        {"measure_text(", "wrap_text_measurement(", "fill_text(", "text_glyph_paint_metadata("});
  check("src/markdown/workspace_preedit.cpp", 55,
        {"TextBidiWindow::max_paragraph_bytes", "text_composition_from_ime(", "draft.emplace(",
         "doc.line_at(", "doc.line_start(", "editor.anchor()", "row.cells.empty()", "text == row.raw"},
        {"row.direction", "doc.source(", "text_bidi_internal", "measure_text(", "project_row("});
  for (auto name : {"workspace_paint", "workspace_table_paint"})
    check("src/markdown/" + std::string(name) + ".cpp", 165,
          {"make_draft(", "draft->paint(", "draft->caret_rect("}, {"TextInputElement", "display_text("});
  check("src/markdown/workspace_focus.cpp", 130,
        {"draft->start_rect(", "old->candidate_rect", ".candidate_rect = candidate"});
  check("tests/ui/mcpp.toml", 220, {"text_composition_layout_test.cpp"});
  check("tests/markdown/mcpp.toml", 90, {"wide_bidi_composition_test.cpp", "wide_preedit_context_test.cpp",
        "wide_preedit_join_workspace_test.cpp", "preedit_break_workspace_test.cpp"});
  check("tests/markdown/preedit_break_workspace_test.cpp", 120,
        {"dispatch_platform_event(", "candidate_rect", "selection_anchor", "surrounding_text", "editor.undo()"},
        {"text_visual_", "TextBidiWindow", "measure_text(", "src/"});
  check("tests/markdown/wide_preedit_join_workspace_test.cpp", 150,
        {"dispatch_platform_event(", "candidate_rect", "selection_anchor", "surrounding_text", "65537"},
        {"text_visual_", "TextBidiWindow", "measure_text(", "src/"});
  check("tests/markdown/wide_preedit_context_test.cpp", 110,
        {"selection_anchor", "candidate_rect", "65537"}, {"text_visual_", "TextBidiWindow", "measure_text("});
  check("tests/markdown/wide_bidi_composition_test.cpp", 165,
        {"dispatch_platform_event(", "candidate_rect", "surrounding_text", "e.undo()"},
        {"text_visual_", "TextBidiWindow", "measure_text(", "src/"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
