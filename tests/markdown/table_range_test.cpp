#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::markdown;

bool matches(const Document& doc, std::string_view expected) {
  Document fresh;
  if (doc.source() != expected || !fresh.reset(expected) || doc.line_count() != fresh.line_count() ||
      doc.blocks().size() != fresh.blocks().size()) return false;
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
  const auto active = [&](std::size_t row, std::size_t column, std::string_view text) {
    return e.table_cell() == TableCell{row, column, e.anchor(), e.head()} &&
           d.source().substr(e.anchor(), e.head() - e.anchor()) == text;
  };
  const std::string mixed =
      "# 头\r\n\r\n  | 城 | 价 | **量** |\r\n  | :--- | ---: | :---: |\n"
      "| 西 | 甲\\|乙 | é |\r| 东 | 42 | 尾 |\n\n| Z | Y |\n|---|---|";
  CHECK(e.reset(mixed) && !e.table_range() && !e.copy_table_range() && !e.clear_table_range());
  CHECK(!e.extend_table_range(1, 0) && !e.paste_table_range("x\ty") && e.find("尾"));
  CHECK(!e.extend_table_range(1, 0) && !e.extend_table_range(0, 1) && !e.table_range());
  CHECK(e.extend_table_range(-1, 0) && active(1, 2, "é"));
  CHECK(e.extend_table_range(0, -1) && active(1, 1, "甲\\|乙"));
  CHECK(e.table_range() == TableRange{2, 2, 2, 1, 1});
  CHECK(e.extend_table_range(0, 1) && e.copy_table_range() == "é\n尾");
  CHECK(e.select_table_range(mixed.find("价")) && active(0, 1, "价"));
  const TableRange reverse{2, 2, 2, 0, 1};
  CHECK(reverse.line(0) == 2 && reverse.line(1) == 4 && reverse.line(2) == 5);
  CHECK(reverse.contains(2, 1) && reverse.contains(4, 2) && reverse.contains(5, 1));
  CHECK(!reverse.contains(3, 1) && !reverse.contains(2, 0) && !reverse.contains(6, 2));
  CHECK(!e.extend_table_range(-1, 0) && !e.extend_table_range(1, 1) && !e.extend_table_range(2, 0));
  CHECK(!e.select_table_range(mixed.find("---")) && !e.select_table_range(mixed.find("Y")));
  CHECK(!e.select_table_range(mixed.find("东") + 1) && !e.select_table_range(mixed.find("é") + 1));
  CHECK(!e.select_table_range(std::string::npos) && e.table_range() == reverse && !e.can_undo());
  CHECK(e.copy_table_range() == "价\t**量**\n甲\\|乙\té\n42\t尾");

  // Input order is always top left to bottom right. Preserve raw inline
  // markup, mixed physical breaks, rule and padding, not TSV line endings.
  const std::string changed =
      "# 头\r\n\r\n  | 城 | a\\|b | 甲\\|乙 |\r\n  | :--- | ---: | :---: |\n"
      "| 西 | 👩🏾‍💻 | *海* |\r| 东 | אבג | 99 |\n\n| Z | Y |\n|---|---|";
  CHECK(e.paste_table_range("a|b\t甲\\|乙\r\n👩🏾‍💻\t*海*\rאבג\t99\n"));
  CHECK(matches(d, changed) && e.table_range() == reverse && active(0, 1, "a\\|b"));
  CHECK(e.copy_table_range() == "a\\|b\t甲\\|乙\n👩🏾‍💻\t*海*\nאבג\t99");
  CHECK(e.undo() && !e.can_undo() && matches(d, mixed) && active(0, 1, "价"));
  const auto history = e.history_bytes();
  CHECK(!e.paste_table_range("1\t2\n3\t4") && !e.paste_table_range("1\t2\n3\n4\t5"));
  CHECK(!e.paste_table_range("1\t2\n3\t4\n5\t\xff") && !e.paste_table_range(std::string_view("a\0b", 3)));
  CHECK(!e.paste_table_range(std::string(1'048'577, 'x')) && !e.paste_table_range(std::string(180'000, 'x')));
  CHECK(d.source() == mixed && e.history_bytes() == history && !e.can_undo() && e.table_range() == reverse);
  CHECK(e.redo() && !e.can_redo() && e.table_range() == reverse && matches(d, changed));
  CHECK(e.paste_table_range("同|值") && e.table_range() == reverse);
  CHECK(e.copy_table_range() == "同\\|值\t同\\|值\n同\\|值\t同\\|值\n同\\|值\t同\\|值");
  CHECK(e.clear_table_range() && e.table_range() == reverse && active(0, 1, ""));
  CHECK(e.copy_table_range() == "\t\n\t\n\t" && d.line(3) == "  | :--- | ---: | :---: |");
  CHECK(e.undo() && active(0, 1, "同\\|值") && e.undo() && d.source() == changed);
  CHECK(e.select(e.anchor(), e.head()) && !e.table_range() && !e.copy_table_range() && e.can_redo());

  // Clearing an edge of a borderless row must not drop the field. A
  // trailing empty single-column row must survive TSV terminator removal.
  CHECK(e.reset("a|b\n---|---\nx|y") && e.paste_table_range("# Title\tB\nv\\\t"));
  CHECK(e.copy_table_range() == "# Title\tB\nv\\\t" && active(1, 1, ""));
  CHECK(d.blocks().size() == 1 && d.blocks().front().kind == BlockKind::table);
  CHECK(e.clear_table_range() && e.copy_table_range() == "\t\n\t" && active(1, 1, ""));
  CHECK(e.undo() && e.undo() && d.source() == "a|b\n---|---\nx|y" && !e.table_range());
  CHECK(e.reset("| A | B |\n|---|---|\n|   | C |") && e.extend_table_range(1, 0));
  const auto column = e.copy_table_range();
  CHECK(column == "A\n\n" && e.find("B") && !e.table_range() && e.paste_table_range(*column));
  CHECK(e.copy_table_range() == column && active(1, 1, "") && e.undo() && active(0, 1, "B"));
  CHECK(e.reset("| A\tB | C |\n|---|---|") && e.extend_table_range(0, 1) && !e.copy_table_range());

  // Validate every target row, not only the opposite corners.
  const std::string ragged = "a|b\n---|---\n|only|\nx|y";
  CHECK(e.reset(ragged) && !e.select_table_range(ragged.find('y')) && !e.table_range());
  CHECK(!e.paste_table_range("1\t2\n3\t4\n5\t6") && d.source() == ragged && !e.can_undo());
  CHECK(e.select(ragged.size(), ragged.size()) && !e.paste_table_range("1\t2") && !e.paste_table_range("1\n2"));
  CHECK(e.reset("|previous|\n|Name|\n|---|\n|value|") && e.find("Name"));
  CHECK(!e.paste_table_range("---") && !e.can_undo() && active(0, 0, "Name"));
  // Removing a backtick in a *later* field must not promote the first
  // field to a fence. A joined separator in a non-head field is unsafe too.
  CHECK(e.reset("```|x`\n---|---\na|b") && e.find("x`") && e.table_cell());
  CHECK(!e.paste_table_range("x") && !e.can_undo() && d.blocks().front().kind == BlockKind::table);
  CHECK(e.reset("a|b\n---|---\nx|y") && !e.paste_table_range("z\u200d\tsecond"));
  CHECK(!e.can_undo() && d.source() == "a|b\n---|---\nx|y");

  // The ZWJ captures the pipe, then the two regional indicators pair
  // across it. Starting the grapheme walk at that pipe loses this context.
  const std::string paired = "a|b\n---|---\n🇦\u200d|🇧";
  const auto last = paired.size();
  CHECK(e.reset(paired) && e.select(last, last) && !e.select_table_cell());
  CHECK(!e.select_table_range(last) && !e.table_range() && !e.paste_table_range("replacement"));
  CHECK(e.anchor() == last && e.head() == last && !e.can_undo() && d.source() == paired);
  CHECK(e.move(-1) && e.head() == d.line_start(2) && e.move(1) && e.head() == last);
  CHECK(e.reset("a|b\n---|---\n🇦\u200d|x") && e.find("x") && e.select_table_range(e.head()));
  CHECK(!e.paste_table_range("🇧") && e.copy_table_range() == "x" && !e.can_undo());

  // Exactly 4096 cells fit. Reject both an oversized selection and a
  // larger paste starting at a single cell, even when the fields exist.
  std::string wide = "|", rule = "|", tsv;
  for (unsigned i = 0; i < 4097; ++i) {
    wide += "a|";
    rule += "---|";
    if (i < 4096) tsv += i ? "\tb" : "b";
  }
  CHECK(e.reset(wide + "\n" + rule) && !e.select_table_range(wide.size() - 2));
  CHECK(!e.paste_table_range(tsv + "\tb") && !e.table_range() && !e.can_undo());
  CHECK(e.select_table_range(wide.size() - 4) && e.paste_table_range(tsv));
  CHECK(e.copy_table_range() == tsv && active(0, 4095, "b") && e.undo() && d.line(0) == wide);
  const std::string huge = "|A|B|\n|---|---|\n|x|" + std::string(1'048'576, 'x') + "|\n|y|z|";
  CHECK(e.reset(huge) && !e.select_table_range(huge.size() - 2) && !e.paste_table_range("x\ny\nz"));
  CHECK(!e.can_undo() && !e.table_range() && d.source() == huge);

  // The TSV itself can be borrowed from the suffix of a large document.
  // A single local splice must not replace that suffix or retain it in history.
  std::string prefix, suffix;
  for (int i = 0; i < 5000; ++i) prefix += "# Lead\n";
  for (int i = 0; i < 4998; ++i) suffix += "# End\n";
  const std::string data = "甲\t乙\r\n丁\t戊\n";
  const std::string before = "| A | B |\r\n| :--- | ---: |\n| x | y |\r";
  const std::string after = "| 甲 | 乙 |\r\n| :--- | ---: |\n| 丁 | 戊 |\r";
  CHECK(e.reset(prefix + before + suffix + data) && d.blocks().size() == 10'000);
  const auto tail = d.blocks().back().id;
  CHECK(e.find("A") && e.paste_table_range(d.source().substr(d.source().size() - data.size())));
  CHECK(e.table_range() == TableRange{5000, 0, 0, 1, 1} && active(1, 1, "戊"));
  CHECK(matches(d, prefix + after + suffix + data) && d.parsed_blocks() <= 2 && d.blocks().back().id == tail);
  CHECK(e.history_bytes() <= before.size() + after.size() && e.undo() && !e.can_undo());
  CHECK(!e.table_range() && active(0, 0, "A") && matches(d, prefix + before + suffix + data));
  CHECK(e.redo() && e.copy_table_range() == "甲\t乙\n丁\t戊" && d.blocks().back().id == tail);
  return 0;
}
