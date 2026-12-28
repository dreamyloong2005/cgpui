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

void check(const std::string& file, int max, Keys required, Keys forbidden = {}) {
  std::ifstream input(std::filesystem::path(CGPUI_SOURCE_ROOT) / file);
  const std::string text{std::istreambuf_iterator<char>(input), {}};
  if (text.empty() || std::ranges::count(text, '\n') + !text.ends_with('\n') > max)
    throw std::runtime_error(file + " missing or oversized");
  for (auto name : required)
    if (!text.contains(name)) throw std::runtime_error(file + " missing " + name);
  for (auto name : forbidden)
    if (text.contains(name)) throw std::runtime_error(file + " must not contain " + name);
}
} // namespace

int main() try {
  const auto logical = {"TextCaretAffinity", "text_visual", "workspace_internal", "cgpui/renderer/"};
  check("src/markdown/editor_cursor.cpp", 165, {"Editor::move("}, logical);
  check("src/markdown/editor_internal.hpp", 90, {"struct Selection"}, logical);
  check("src/markdown/workspace_row_internal.hpp", 50, {"struct WorkspaceRow"});
  check("src/markdown/workspace_row.cpp", 60, {"WorkspaceRow::display(", "WorkspaceRow::column(",
        "WorkspaceRow::measure(", "direction->measure("});
  check("src/markdown/workspace_projection.cpp", 100, {"TextBidiWindow::resolve(", "keeps_window(", "visual.affinity("},
        {"measure_text(raw", "measure_rich_text(raw", "text_bidi_internal"});
  check("src/markdown/workspace_paint.cpp", 165, {"fill_measured_text("}, {"text_bidi_internal"});
  check("src/markdown/workspace_table_range.cpp", 85, {"paint_selection(", "measured"});
  check("src/ui/paint_text.cpp", 100, {"PaintList::fill_measured_text(", "detail::layout_text_paint("},
        {"wrap_text_measurement(", "markdown/"});
  check("tests/markdown/mcpp.toml", 90, {"wide_bidi_workspace_test.cpp"});
  check("tests/markdown/wide_bidi_workspace_test.cpp", 165, {"dispatch_pointer_move(", "source_window(",
        "ime_text_input_placement"}, {"TextBidiWindow", "measure_text(", "text_visual_", "src/"});
  check("src/markdown/workspace_visual_internal.hpp", 45, {"struct WorkspaceCaret", "struct VisualField"});
  const auto shared = {"src/renderer/", "text_visual_internal", "shape_text(", "layout_tables("};
  check("src/markdown/workspace_visual.cpp", 145, {"text_visual_step(", "text_visual_line_edge(",
        "text_visual_selection_edge(", "navigation_row(", "if (row.literal) return move_wide(",
        "if (row.literal) return enter_wide("}, shared);
  check("src/markdown/workspace_wide_navigation.cpp", 85, {"TextBidiNavigation::resolve(", "editor.revision()",
        "wide_base", "wide_order->step(", "wide_order->selection_edge(", "wide_order->line_edge(", "select_visual("},
        {"measure_text(", "measure_rich_text(", "shape_text(", "src/renderer/", "project_row(", "navigation_row("});
  check("tests/markdown/mcpp.toml", 90, {"wide_bidi_navigation_workspace_test.cpp"});
  check("tests/markdown/wide_bidi_navigation_workspace_test.cpp", 165,
        {"dispatch_keystroke(", "source_window(", "ime_text_input_placement", "e.undo()"},
        {"TextBidiNavigation", "measure_text(", "text_visual_", "src/"});
  check("tests/markdown/mcpp.toml", 90, {"wide_bidi_seam_workspace_test.cpp"});
  check("tests/markdown/wide_bidi_seam_workspace_test.cpp", 125,
        {"dispatch_pointer_button(", "key(117)", "surrounding_text", "candidate_rect"},
        {"TextBidiNavigation", "measure_text(", "text_visual_", "src/"});
  check("tests/markdown/mcpp.toml", 90, {"wide_bidi_stop_workspace_test.cpp"});
  check("tests/markdown/wide_bidi_stop_workspace_test.cpp", 135,
        {"dispatch_keystroke(", "source_window(", "e.select(", "e.can_undo()"},
        {"TextBidiNavigation", "measure_text(", "text_visual_", "src/"});
  check("src/markdown/line_window.cpp", 60, {"prefer_previous", "index_near("},
        {"TextCaretAffinity", "TextBidi", "cgpui/renderer/"});
  check("src/markdown/workspace_visual_field.cpp", 115, {"editor.revision()", "VisualField::pointer_source(",
        "next_cursor(", "measure_rich_text("}, shared);
  check("src/markdown/workspace_key.cpp", 165, {"move_visual(", "editor.move_visible("});
  for (auto name : {"workspace_input", "workspace_tables"})
    check("src/markdown/" + std::string(name) + ".cpp", 165, {"pointer_source("});
  for (auto name : {"workspace_paint", "workspace_table_paint"})
    check("src/markdown/" + std::string(name) + ".cpp", 165, {"visual.affinity("});
  for (auto file : {"rich_bidi_navigation_workspace_test.cpp", "rich_bidi_boundaries_workspace_test.cpp"}) {
    check("tests/markdown/mcpp.toml", 90, {file});
    check("tests/markdown/" + std::string(file), 165, {"dispatch_keystroke(", "ime_text_input_placement"},
          {"text_visual_", "measure_rich_text(", "src/"});
  }
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
