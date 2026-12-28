#include "cgpui/markdown/editor.hpp"

#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::markdown;

bool matches(const Document& doc, std::string_view expected) {
  Document fresh;
  if (doc.source() != expected || !fresh.reset(expected) ||
      doc.blocks().size() != fresh.blocks().size() || doc.line_count() != fresh.line_count()) return false;
  for (std::size_t i = 0; i < doc.blocks().size(); ++i) {
    const auto a = doc.blocks()[i], b = fresh.blocks()[i];
    if (a.kind != b.kind || a.begin != b.begin || a.end != b.end) return false;
  }
  for (std::size_t i = 0; i < doc.line_count(); ++i)
    if (doc.line_start(i) != fresh.line_start(i)) return false;
  return true;
}
} // namespace

int main() {
  Editor e;
  const auto& d = e.document();
  const auto selected = [&](std::size_t row, std::size_t column, std::string_view text) {
    return e.table_cell() == TableCell{row, column, e.anchor(), e.head()} &&
           d.source().substr(e.anchor(), e.head() - e.anchor()) == text;
  };
  const std::string mixed =
      "  | 名\\|称 | é | **🧭** |\r\n"
      "  | :--- | :---: | ---: |\n"
      "甲\\\\|  | אבג\r"
      "| 👩🏾‍💻 | x | 尾 |";
  CHECK(e.reset(mixed) && d.blocks().size() == 1 && d.blocks()[0].kind == BlockKind::table);
  CHECK(e.select_table_cell() && selected(0, 0, "名\\|称"));
  CHECK(!e.move_table_cell(-1) && !e.move_table_cell(0) && !e.move_table_cell(2));
  CHECK(e.move_table_cell(1) && selected(0, 1, "é"));
  CHECK(e.move_table_cell(1) && selected(0, 2, "**🧭**"));
  CHECK(e.move_table_cell(1) && selected(1, 0, "甲\\\\"));
  CHECK(e.move_table_cell(1) && selected(1, 1, "") && e.head() == mixed.find("|  |") + 2);
  CHECK(e.move_table_cell(1) && selected(1, 2, "אבג"));
  CHECK(e.move_table_cell(1) && selected(2, 0, "👩🏾‍💻"));
  CHECK(e.move_table_cell(-1) && selected(1, 2, "אבג"));
  CHECK(e.move_table_cell(-1) && e.move_table_cell(-1) && e.move_table_cell(-1));
  CHECK(selected(0, 2, "**🧭**") && !e.can_undo() && !e.remove_table_row());
  CHECK(e.find(":---") && !e.table_cell() && !e.select_table_cell() && !e.move_table_cell(1));
  CHECK(!e.insert_table_column() && !e.remove_table_column() && !e.remove_table_row());
  CHECK(e.select(mixed.size(), mixed.size()) && e.select_table_cell() && selected(2, 2, "尾"));
  CHECK(!e.move_table_cell(1) && e.remove_table_row() && selected(1, 2, "אבג"));
  CHECK(matches(d, mixed.substr(0, mixed.rfind('\r'))));
  CHECK(e.undo() && d.source() == mixed && selected(2, 2, "尾"));
  CHECK(e.select(mixed.size(), mixed.size()) && e.insert_table_row());
  CHECK(matches(d, mixed + "\r\n|   |   |   |") && e.remove_table_row() && matches(d, mixed));

  // Remove a complete body row, keeping the table header and rule even
  // after the last row disappears. A terminal newline remains terminal.
  CHECK(e.reset("a|b\n---|---\n1|2\r\n3|4\n") && e.find("2") && e.remove_table_row());
  CHECK(matches(d, "a|b\n---|---\n3|4\n") && selected(1, 1, "4"));
  CHECK(e.remove_table_row() && matches(d, "a|b\n---|---\n") && selected(0, 1, "b"));
  CHECK(e.select(d.source().size(), d.source().size()) && !e.table_cell() && !e.insert_table_row());
  const std::string mixed_breaks = "a|b\r\n---|---\nx|y\n";
  CHECK(e.reset(mixed_breaks) && e.insert_table_row() && e.remove_table_row() && matches(d, mixed_breaks));
  CHECK(e.find("y") && e.insert_table_row() && e.remove_table_row() && matches(d, mixed_breaks));

  // Deletion must not fuse the rule's CR and the following empty row's LF.
  const std::string separate = "a|b\n---|---\rx|1\n\n# tail";
  CHECK(e.reset(separate) && e.find("x") && e.replace("Y") && e.undo());
  const auto revision = e.revision();
  CHECK(!e.remove_table_row() && e.revision() == revision && matches(d, separate));
  CHECK(selected(1, 0, "x") && !e.can_undo() && e.redo() && d.line(2) == "Y|1");
  CHECK(e.reset("a|b\n---|---\rx|1\n\r\n# tail") && e.find("x") && e.remove_table_row());
  CHECK(matches(d, "a|b\n---|---\r\r\n# tail") && d.line(2).empty());

  // Here TextModel joins the ZWJ and pipe. Never silently extend a
  // structural selection to consume the surviving field's separator.
  const std::string joined = "a|b\n---|---\nx|y\nz\u200d|w";
  CHECK(e.reset(joined) && e.find("x") && e.insert_table_column() && e.undo());
  CHECK(!e.remove_table_row() && d.source() == joined && selected(1, 0, "x"));
  CHECK(!e.can_undo() && e.can_redo() && e.redo() && selected(1, 1, ""));
  CHECK(e.reset(joined) && e.find("w") && e.insert_table_row() && e.undo());
  CHECK(!e.remove_table_column() && d.source() == joined && selected(2, 1, "w"));
  CHECK(!e.can_undo() && e.can_redo() && e.redo() && selected(3, 0, ""));

  // A column is a single splice of this table, regardless of document size.
  std::string prefix, suffix;
  for (int i = 0; i < 5000; ++i) prefix += "# Lead\n";
  for (int i = 0; i < 4999; ++i) suffix += "# End\n";
  const std::string before = "| A\\|x | B |\r\n| :--- | ---: |\r  x\\\\| y\n| 中 |  | \t\r\n";
  const std::string after = "| A\\|x |   | B |\r\n| :--- | --- | ---: |\r  x\\\\|   | y\n| 中 |   |  | \t\r\n";
  CHECK(e.reset(prefix + before + suffix) && d.blocks().size() == 10'000);
  const auto tail = d.blocks().back().id;
  CHECK(e.find("中") && e.select(e.head(), e.anchor()));
  const auto anchor = e.anchor(), head = e.head();
  CHECK(e.insert_table_column() && selected(2, 1, "") && matches(d, prefix + after + suffix));
  CHECK(d.parsed_blocks() <= 2 && d.blocks().back().id == tail);
  CHECK(e.history_bytes() <= before.size() + after.size());
  CHECK(e.undo() && e.anchor() == anchor && e.head() == head && !e.can_undo());
  CHECK(matches(d, prefix + before + suffix) && e.redo() && selected(2, 1, ""));
  CHECK(e.remove_table_column() && selected(2, 1, "") && matches(d, prefix + before + suffix));
  CHECK(d.blocks().back().id == tail);

  // Preserve unique edge syntax: a blank end cell needs a closing pipe;
  // a slash immediately before an added pipe must not escape the pipe.
  const std::string plain = "A | B\n:--- | ---:\nx | y\\";
  CHECK(e.reset(plain) && e.select(plain.size(), plain.size()) && e.insert_table_column());
  CHECK(matches(d, "A | B |   |\n:--- | ---: | --- |\nx | y\\ |   |") && selected(1, 2, ""));
  CHECK(e.replace("水") && d.line(2) == "x | y\\ | 水  |");
  CHECK(e.undo() && e.undo() && d.source() == plain && e.head() == plain.size());
  CHECK(e.remove_table_column() && matches(d, "A |\n:--- |\nx |") && selected(1, 0, "x"));
  CHECK(!e.remove_table_column() && e.undo() && d.source() == plain);
  CHECK(e.find("A") && e.remove_table_column() && matches(d, "| B\n| ---:\n| y\\"));
  CHECK(selected(0, 0, "B") && !e.remove_table_column());
  CHECK(e.reset("|a|b|c|\n|---|:---:|---:|\n|1|2|3|") && e.find("b") && e.remove_table_column());
  CHECK(matches(d, "|a|c|\n|---|---:|\n|1|3|") && selected(0, 1, "c"));
  CHECK(e.find("1") && e.remove_table_column() && matches(d, "|c|\n|---:|\n|3|") && selected(1, 0, "3"));

  // Failed edits cannot leave a partially changed row or discard redo.
  const std::string ragged = "a|b\n---|---\n1|2\n|only|";
  CHECK(e.reset(ragged) && e.insert_table_row() && e.undo());
  CHECK(!e.insert_table_column() && !e.remove_table_column() && !e.head() && !e.can_undo());
  CHECK(d.source() == ragged && e.can_redo() && e.redo());
  CHECK(e.reset("|previous|\nName | ---\n--- | ---\na | b") && e.find("Name"));
  CHECK(!e.remove_table_column() && !e.can_undo()); // Would reclassify the preceding paragraph.
  CHECK(e.reset("~~~\na|b\n---|---\n~~~") && e.find("a"));
  CHECK(!e.table_cell() && !e.insert_table_column() && !e.remove_table_column() && !e.remove_table_row());
  return 0;
}
