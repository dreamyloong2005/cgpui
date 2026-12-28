#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui::markdown;
  using enum TableAlignment;
  Editor editor;
  const auto& doc = editor.document();

  // A delimiter-looking string elsewhere, indentation, tabs, escaped
  // separators and mixed line endings must survive a column change.
  const std::string prefix = "# -----\r\n\r\n  | 名\\|称 | Price | 空 |\r\n  | ---: | \t";
  const std::string suffix = " \t| :--- |\r\n| A\\|B | €42 |   |\r| C | 99 | D |\n\n# End\n";
  const auto source = [&](const char* marker) { return prefix + marker + suffix; };
  const auto original = source("-----");
  CHECK(editor.reset(original) && editor.find("€42"));
  const auto tail_id = doc.blocks().back().id;
  const auto start = editor.anchor(), end = editor.head();
  CHECK(editor.select(end, start) && editor.table_alignment() == automatic);
  CHECK(!editor.set_table_alignment(automatic) && !editor.can_undo());
  CHECK(editor.set_table_alignment(left) && doc.source() == source(":-----"));
  CHECK(editor.anchor() == end + 1 && editor.head() == start + 1 && editor.history_bytes() == 1);
  CHECK(editor.table_alignment() == left && editor.set_table_alignment(center));
  CHECK(doc.source() == source(":-----:") && editor.table_alignment() == center);
  CHECK(editor.anchor() == end + 2 && editor.head() == start + 2 && editor.history_bytes() == 2);
  CHECK(editor.set_table_alignment(right) && doc.source() == source("-----:"));
  CHECK(editor.table_alignment() == right && editor.anchor() == end + 1 && editor.head() == start + 1);
  CHECK(editor.set_table_alignment(automatic) && doc.source() == original);
  CHECK(doc.blocks().back().id == tail_id && editor.history_bytes() == 4);

  CHECK(editor.undo() && doc.source() == source("-----:") && editor.table_alignment() == right);
  CHECK(!editor.set_table_alignment(right) && !editor.set_table_alignment(static_cast<TableAlignment>(99)));
  CHECK(editor.history_bytes() == 4 && editor.can_redo());
  CHECK(editor.redo() && doc.source() == original && editor.head() == start && editor.anchor() == end);
  CHECK(editor.undo() && editor.undo() && editor.table_alignment() == center);
  CHECK(editor.undo() && editor.undo() && !editor.can_undo() && doc.source() == original);
  CHECK(editor.head() == start && editor.anchor() == end);

  // Both directions across the rule, including an anchor inside a marker.
  const auto header = original.find("Price");
  CHECK(editor.select(header, start) && editor.set_table_alignment(center));
  CHECK(editor.anchor() == header && editor.head() == start + 2 && doc.source() == source(":-----:"));
  CHECK(editor.select(start + 2, header) && editor.set_table_alignment(automatic));
  CHECK(editor.anchor() == start && editor.head() == header && doc.source() == original);
  const auto dash = prefix.size() + 3;
  CHECK(editor.select(dash, header) && editor.set_table_alignment(left));
  CHECK(editor.anchor() == dash + 1 && editor.head() == header);
  CHECK(editor.set_table_alignment(right) && doc.source() == source("-----:"));
  CHECK(editor.anchor() == dash && editor.head() == header);
  CHECK(editor.undo() && editor.anchor() == dash + 1 && doc.source() == source(":-----"));

  // Formatting never converts a rectangle to a linear selection.
  CHECK(editor.reset(original) && editor.select(header, header) && editor.extend_table_range(1, 0));
  const auto range = editor.table_range();
  CHECK(range && editor.copy_table_range() == "Price\n€42");
  CHECK(editor.set_table_alignment(center) && editor.table_range() == range);
  CHECK(editor.anchor() == start + 2 && editor.head() == end + 2 && editor.copy_table_range() == "Price\n€42");
  CHECK(editor.undo() && editor.table_range() == range && editor.redo() && editor.table_range() == range);
  CHECK(editor.clear_table_range() && editor.copy_table_range() == "\n\n");
  CHECK(editor.undo() && editor.copy_table_range() == "Price\n€42");

  // Two more rule bytes would invalidate this reverse, cross-rule range.
  std::string full = "a|b\n---|---\nx|";
  full.resize(1024 * 1024 - 1, 'z');
  CHECK(editor.reset(full) && editor.find("x") && editor.extend_table_range(-1, 0));
  const auto reverse = editor.table_range();
  CHECK(!editor.set_table_alignment(center) && !editor.can_undo() && editor.table_range() == reverse);
  CHECK(editor.set_table_alignment(left) && editor.table_range() == reverse && editor.copy_table_range() == "a\nx");
  CHECK(editor.undo() && editor.table_range() == reverse && editor.redo() && editor.copy_table_range() == "a\nx");

  // An empty body cell is still aligned by its delimiter. The row's own
  // spaces, the adjacent column and the header are not reformatted.
  const auto blank = original.find("|   |") + 2;
  CHECK(editor.reset(original) && editor.select(blank, blank) && editor.table_alignment() == left);
  CHECK(editor.set_table_alignment(center) && editor.anchor() == blank + 1 && editor.head() == blank + 1);
  auto centered = original;
  centered.insert(centered.find(":--- |") + 4, ":");
  CHECK(doc.source() == centered && editor.undo() && doc.source() == original);
  CHECK(editor.find("A\\|B") && editor.table_alignment() == right);

  // A borderless table can end at the rule. Extra body cells with no
  // corresponding field must never overwrite the last declared column.
  CHECK(editor.reset("x | y\r\n--- | :------\t") && editor.find("y"));
  CHECK(editor.set_table_alignment(right) && doc.source() == "x | y\r\n--- | ------:\t");
  CHECK(editor.reset("x|y\n---|---\n1|2|3") && editor.find("3"));
  CHECK(editor.table_cell() && !editor.table_alignment() && !editor.set_table_alignment(left));
  CHECK(editor.find("2") && editor.set_table_alignment(right) && doc.source() == "x|y\n---|---:\n1|2|3");
  CHECK(editor.undo() && editor.find("---") && !editor.table_alignment());
  CHECK(!editor.set_table_alignment(center) && editor.can_redo() && editor.redo());
  for (const auto* invalid : {"", "plain", "x|y\n--|---\n1|2", "x|y\n---|:---::\n1|2",
                              "~~~\nx|y\n---|---\n~~~"}) {
    CHECK(editor.reset(invalid) && !editor.table_alignment() && !editor.set_table_alignment(right));
    CHECK(doc.source() == invalid && !editor.can_undo());
  }
  return 0;
}
