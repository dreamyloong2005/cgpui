#include "cgpui/renderer/text/text_wrapping.hpp"
#include "cgpui/ui/detail/text_grapheme.hpp"
#include "cgpui/ui/text_model.hpp"

#include <iostream>
#include <string>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using Text = std::string_view;

bool wrap(Text left, Text sep, Text right) {
  const auto text = std::string(left).append(sep).append(right);
  const auto after = left.size() + sep.size();
  const auto m = measure_text(text);
  const auto layout = wrap_text_measurement(m, 0);
  CHECK(layout.lines.size() == 2);
  const auto &a = layout.lines[0], &b = layout.lines[1];
  CHECK(a.byte_start == 0 && a.byte_end == left.size() && a.break_kind == TextWrapBreakKind::hard);
  CHECK(b.byte_start == after && b.byte_end == text.size() && b.break_kind == TextWrapBreakKind::none);
  CHECK(a.column_end + 1 == b.column_start && b.column_end == m.grapheme_columns.size());
  const auto& column = m.grapheme_columns[a.column_end];
  CHECK(column.byte_start == left.size() && column.byte_end == after);
  const auto paint = text_glyph_paint_metadata(m.shape_run, layout.lines, {});
  bool found = false;
  for (const auto& glyph : paint) {
    const auto offset = glyph.key.byte_offset;
    CHECK(offset < left.size() || offset >= after);
    if (offset >= after && offset + glyph.key.byte_length == text.size()) found = true;
  }
  CHECK(right.empty() || found);
  return true;
}

bool edit(Text sep) {
  const auto text = std::string("ab").append(sep).append("cd");
  const auto after = 2 + sep.size();
  TextModel model(text);
  CHECK(model.line_count() == 2 && model.line_index_at(after) == 1);
  for (auto i = std::size_t{2}; i < after; ++i) {
    CHECK(model.line_index_at(i) == 0 && model.line_start_offset(i) == 0 && model.line_end_offset(i) == 2);
    CHECK(model.line_selection_range_at(i).end == 2);
  }
  model.set_selection(0, 0);
  CHECK(model.move_cursor_line_end() && model.cursor() == 2);
  CHECK(model.move_cursor_next() && model.cursor() == after);
  CHECK(model.move_cursor_previous() && model.cursor() == 2);
  CHECK(model.apply_edit_action(TextEditAction::extend_next) && model.selected_text() == sep);
  model.clear_selection();
  CHECK(model.backspace() && model.text() == "abcd" && model.cursor() == 2);
  CHECK(model.undo() && model.text() == text && model.cursor() == after);
  CHECK(model.move_cursor_previous() && model.delete_forward() && model.text() == "abcd");
  CHECK(model.undo() && model.cursor() == 2 && model.redo() && model.text() == "abcd");
  return true;
}

bool vertical() {
  const std::string mark = "\u0712\u0730", flag = "🇦🇧";
  TextModel model("aX\r\n" + mark + "Y\r\n\n" + flag + "Z\r中");
  const auto second = 4 + mark.size(), fourth = second + 4 + flag.size();
  CHECK(model.line_count() == 5);
  model.set_selection(1, 1);
  CHECK(model.move_cursor_next_line() && model.cursor() == second);
  CHECK(model.move_cursor_next_line() && model.cursor() == second + 3);
  CHECK(model.move_cursor_next_line() && model.cursor() == fourth);
  CHECK(model.move_cursor_next_line() && model.cursor() == model.text().size());
  CHECK(model.apply_edit_action(TextEditAction::extend_previous_line) && model.cursor() == fourth);
  CHECK(model.apply_edit_action(TextEditAction::extend_previous_line) && model.cursor() == second + 3);
  CHECK(model.apply_edit_action(TextEditAction::extend_previous_line) && model.cursor() == second);
  CHECK(model.apply_edit_action(TextEditAction::extend_previous_line) && model.cursor() == 1);
  CHECK(model.selected_text() == model.text().substr(1));
  return true;
}

bool boundaries() {
  for (Text sep : {"\r\n", "\r", "\n"}) {
    const auto text = std::string("\u200d").append(sep).append("\u0730X");
    const auto after = 3 + sep.size();
    CHECK(detail::next_grapheme_boundary(text, 0) == 3);
    CHECK(detail::next_grapheme_boundary(text, 3) == after);
    CHECK(detail::next_grapheme_boundary(text, after) == after + 2);
    if (sep.size() == 2) CHECK(!detail::can_restart_grapheme(text, 4));
  }
  return true;
}

bool rejoin() {
  // Removing a hard break can make the old line end an invalid stop.
  for (const auto& pair : {std::pair{"\u0712", "\u0730"}, {"a\u200d", "X"}, {"🇦", "🇧"}, {"\r", "\n"}}) {
    const std::string left(pair.first), right(pair.second);
    const auto joined = left + right;
    const auto original = left + "\r\n" + right + "!";
    const auto at = left.size();
    for (int action = 0; action < 3; ++action) {
      TextModel m(original);
      if (action == 0) m.set_selection(at + 2, at + 2);
      if (action == 1) m.set_selection(at, at);
      if (action == 2) m.set_selection(at + 2, at);
      CHECK(action == 0 ? m.backspace() : m.delete_forward());
      CHECK(m.text() == joined + "!" && m.cursor() == joined.size() && m.selection().collapsed);
      CHECK(m.undo() && m.text() == original && m.redo() && m.cursor() == joined.size());
      CHECK(m.backspace() && m.text() == "!");
    }
    TextModel m(original);
    m.set_selection(at, at + 2);
    m.insert_text("x");
    CHECK(m.text() == left + "x" + right + "!");
    TextModel insertion(right + "!");
    insertion.set_selection(0, 0);
    insertion.insert_text(left);
    CHECK(insertion.cursor() == joined.size() && insertion.undo());
    insertion.set_composition_text(left);
    insertion.commit_composition();
    CHECK(insertion.cursor() == joined.size() && insertion.text() == joined + "!");
  }
  return true;
}
} // namespace

int main() {
  bool ok = boundaries() && rejoin();
  for (Text sep : {"\r\n", "\r", "\n"}) ok = edit(sep) && ok;
  ok = vertical() && ok;
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (Text sep : {"\r\n", "\r", "\n"}) {
      for (Text left : {"a\u200d", "\u200d", "🇦", "", "\u0712\u0730"})
        for (Text right : {"X", "\u0730X", "\u200dX", "🇧X", "\ufe0fX", ""})
          if (!wrap(left, sep, right)) { ok = false; break; }
    }
  }
  return ok ? 0 : 1;
}
