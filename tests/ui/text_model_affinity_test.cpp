#include "cgpui/ui/text_model.hpp"

#include <initializer_list>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using enum TextEditAction;
  using enum TextCaretAffinity;
  TextModel model("L\u05d0\u05d1R");
  CHECK(!model.caret_affinity());
  model.set_selection(5, 1, upstream);
  CHECK(model.selected_text() == "\u05d0\u05d1" && model.cursor() == 1 && model.caret_affinity() == upstream);
  model.set_selection(5, 1, downstream);
  CHECK(model.selection_anchor() == 5 && model.selection_head() == 1 && model.caret_affinity() == downstream);
  CHECK(model.edit_history_clean() && model.edit_history_status().revision == 0 && !model.can_undo());
  model.set_selection(5, 1);
  CHECK(!model.caret_affinity());
  model.set_selection(99, 1, upstream);
  CHECK(model.selection_anchor() == 6 && model.cursor() == 1);
  model.clear_selection();
  CHECK(!model.caret_affinity() && model.selection().collapsed && model.cursor() == 1);

  // Logical navigation remains grapheme-based, even with a supplied visual side.
  model.set_selection(1, 1, upstream);
  CHECK(model.move_cursor_next() && model.cursor() == 3 && !model.caret_affinity());
  TextModel lines("abcd\r\nz\r\nabcd");
  struct Pair { TextEditAction previous, next; };
  for (const auto pair : {Pair{move_previous, move_next}, {extend_previous, extend_next},
                          {move_previous_word, move_next_word}, {extend_previous_word, extend_next_word},
                          {move_line_start, move_line_end}, {extend_line_start, extend_line_end},
                          {move_previous_line, move_next_line}, {extend_previous_line, extend_next_line}}) {
    for (auto action : {pair.previous, pair.next}) {
      const auto edge = action == pair.previous ? 0 : lines.text().size();
      lines.set_selection(edge, edge, upstream);
      CHECK(!lines.apply_edit_action(action) && lines.caret_affinity() == upstream);
      const auto start = action == pair.previous ? 12U : 3U;
      lines.set_selection(start, start, downstream);
      CHECK(lines.apply_edit_action(action) && lines.cursor() != start && !lines.caret_affinity());
    }
  }
  lines.set_selection(3, 3, upstream);
  CHECK(lines.apply_edit_action(extend_next_line) && lines.cursor() == 7);
  CHECK(lines.apply_edit_action(extend_next_line) && lines.cursor() == 12);
  CHECK(lines.selection_anchor() == 3 && !lines.can_undo());

  model.set_selection(0, 0, upstream);
  CHECK(!model.backspace() && !model.undo() && !model.redo() && !model.delete_surrounding_text(0, 0));
  model.insert_text("");
  CHECK(model.caret_affinity() == upstream && !model.can_undo());
  CHECK(model.delete_forward() && model.cursor() == 0 && !model.caret_affinity());
  model.set_selection(0, 0, downstream);
  CHECK(model.undo() && !model.caret_affinity());
  model.set_selection(0, 0, upstream);
  CHECK(model.redo() && !model.caret_affinity() && model.undo());
  model.set_selection(5, 1, upstream);
  model.insert_text("X");
  CHECK(!model.caret_affinity() && model.text() == "LXR");
  CHECK(model.undo() && model.selection_anchor() == 5 && model.selection_head() == 1);
  CHECK(!model.caret_affinity());

  // The preedit hides the original caret, but only a real mutation invalidates it.
  model.set_selection(1, 1, upstream);
  model.set_composition_text("one");
  model.set_composition_text("two");
  CHECK(model.has_composition() && !model.caret_affinity());
  model.cancel_composition();
  CHECK(model.caret_affinity() == upstream && !model.can_undo() && model.can_redo());
  model.set_composition_text("X");
  model.commit_composition();
  CHECK(!model.caret_affinity() && model.cursor() == 2 && !model.can_redo());
  CHECK(model.undo() && model.cursor() == 1 && !model.caret_affinity());
  model.set_selection(1, 1, upstream);
  model.set_composition_text("Y");
  CHECK(model.delete_surrounding_text(0, 2));
  model.cancel_composition();
  CHECK(!model.caret_affinity() && model.cursor() == 1 && model.text() == "L\u05d1R");
  CHECK(model.undo() && !model.caret_affinity() && model.text() == "L\u05d0\u05d1R");
  return 0;
}
