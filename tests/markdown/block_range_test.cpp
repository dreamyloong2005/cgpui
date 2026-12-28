#include "cgpui/markdown/editor.hpp"

#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;
using enum BlockKind;

bool equivalent(const Document& doc) {
  Document fresh;
  if (!fresh.reset(doc.source()) || fresh.blocks().size() != doc.blocks().size() ||
      fresh.line_count() != doc.line_count()) return false;
  for (std::size_t i = 0; i < doc.blocks().size(); ++i) {
    auto block = fresh.blocks()[i];
    block.id = doc.blocks()[i].id;
    if (block != doc.blocks()[i]) return false;
  }
  for (std::size_t i = 0; i < doc.line_count(); ++i)
    if (doc.line_start(i) != fresh.line_start(i) || doc.line(i) != fresh.line(i)) return false;
  return true;
}
} // namespace

int main() {
  Editor e;
  const auto& d = e.document();
  const auto select_all = [&] { return e.select(0, d.source().size()); };
  const auto at = [&](std::size_t row) { return d.block_at(d.line_start(row))->kind; };
  const auto caret = [&](std::size_t pos) { return e.select(pos, pos); };
  constexpr Text original = "- parent\r\n  + [X] 👩🏽‍💻\r  009) [ ] 海湾\n# last";
  CHECK(e.reset(original));
  const auto tail = d.blocks().back().id;
  CHECK(e.select(d.line_start(3), d.line_start(1)));
  CHECK(!e.indent_list(0) && !e.quote_lines(2) && !e.can_undo());
  CHECK(e.indent_list(1) && equivalent(d));
  CHECK(d.line(1) == "    + [X] 👩🏽‍💻" && d.line(2) == "    009) [ ] 海湾");
  CHECK(at(1) == list && at(2) == list && d.blocks().back().id == tail);
  CHECK(e.anchor() == d.line_start(3) && e.head() == d.line_start(1) + 2);
  CHECK(e.indent_list(1) && equivalent(d) && d.line(1).starts_with("      +"));
  CHECK(e.toggle_task() && d.line(1) == "      + [ ] 👩🏽‍💻" && d.line(2) == "      009) [x] 海湾");
  CHECK(e.undo() && e.undo() && e.undo() && d.source() == original && !e.can_undo());
  CHECK(e.head() == d.line_start(1) && e.anchor() == d.line_start(3));
  CHECK(e.redo() && e.indent_list(-1) && d.source() == original && !e.can_redo());

  // Deep list membership is the one non-neutral parser boundary.
  CHECK(e.reset("- parent\n    - child\n      - grandchild\nplain\n# tail"));
  CHECK(at(1) == list && at(2) == list && e.select(0, 2) && e.replace(""));
  CHECK(at(1) == paragraph && at(2) == paragraph && equivalent(d));
  CHECK(e.undo() && equivalent(d) && at(2) == list);
  CHECK(e.select(0, d.line_start(1)) && e.replace("") && at(0) == paragraph && equivalent(d));
  CHECK(e.undo() && e.select(0, 2) && e.replace("# ") && equivalent(d));
  CHECK(at(1) == paragraph && e.undo() && at(1) == list && equivalent(d));

  CHECK(e.reset("title\r\n\n> > 海\r2) [X] ok\n") && select_all() && e.quote_lines(1));
  CHECK(d.source() == "> title\r\n> \n> > > 海\r> 2) [X] ok\n");
  CHECK(e.anchor() == 2 && e.head() == d.source().size() && equivalent(d));
  CHECK(e.quote_lines(-1) && d.source() == "title\r\n\n> > 海\r2) [X] ok\n" && !e.anchor());
  CHECK(e.reset("> > 009) [x] item\r\n> >   - [ ] next") && select_all());
  CHECK(e.toggle_task() && d.source() == "> > 009) [ ] item\r\n> >   - [x] next");
  CHECK(e.indent_list(1) && e.indent_list(-1) && d.line(1) == "> >   - [x] next");
  CHECK(caret(d.source().size()) && e.continue_block() && d.line(2) == "> >   - [ ] ");
  CHECK(e.continue_block() && d.line(2) == "> > " && e.continue_block() && d.line(2) == "> ");
  CHECK(e.continue_block() && d.line(2).empty() && equivalent(d));
  CHECK(e.reset(">- item") && e.indent_list(1) && d.source() == ">   - item");
  CHECK(e.indent_list(-1) && d.source() == "> - item" && !e.indent_list(-1));
  CHECK(e.reset("a\r> \nb") && caret(2) && !e.quote_lines(-1) && d.line_count() == 3);
  CHECK(e.reset("> ok\n> ~~~cpp\n> end") && select_all() && !e.quote_lines(-1) && !e.can_undo());

  for (const Text s : {"- [ ] ok\n- no box", "- [ ] ok\n\n- [X] rest",
                       "- [ ] ok\n> text", "- [ ] ok\n- [x](url)"}) {
    CHECK(e.reset(s) && select_all() && !e.toggle_task() && !e.can_undo() && d.source() == s);
  }
  for (const Text s : {"- [ ] ok\n~~~\n- [ ] code\n~~~", "- [x] ok\nA|B\n---|---\na|b"}) {
    CHECK(e.reset(s) && select_all() && !e.quote_lines(1) && !e.indent_list(1) && !e.toggle_task());
    CHECK(!e.can_undo() && d.source() == s && e.head() == s.size());
  }
  CHECK(e.reset("  - x\n- y") && select_all() && !e.indent_list(1) && !e.indent_list(-1));
  CHECK(e.reset("A|B\n---|---\na|b") && e.extend_table_range(1, 0));
  CHECK(!e.quote_lines(1) && !e.indent_list(1) && !e.toggle_task() && e.table_range());
  CHECK(e.reset("> - [ ] text") && e.toggle_task() && e.history_bytes() == 2 && e.undo());
  CHECK(!e.indent_list(-1) && e.can_redo() && e.redo() && d.source() == "> - [x] text");

  CHECK(e.reset("- parent\n  - a | b\n---|---\nc|d") && caret(d.line_start(1)));
  CHECK(!e.indent_list(1) && !e.can_undo() && at(1) == list);
  CHECK(e.reset("```cpp\n- x\n") && caret(d.source().size()));
  CHECK(!e.quote_lines(1) && !e.can_undo());
  CHECK(e.reset("```cpp\n```\n") && caret(d.source().size()));
  CHECK(e.quote_lines(1) && at(2) == quote && equivalent(d));
  CHECK(e.reset("# h\n    code\n# end"));
  const auto plain = d.blocks()[1].id;
  CHECK(e.select(0, 2) && e.replace("- ") && d.blocks()[1].id == plain && equivalent(d));
  CHECK(e.undo() && d.blocks()[1].id == plain && equivalent(d));

  std::string many;
  for (int i = 0; i < 10'000; ++i) many += "- [ ] data\r\n";
  CHECK(e.reset(many) && e.select(d.line_start(4'000), d.line_start(6'000)));
  const auto id = d.blocks().back().id;
  CHECK(e.toggle_task() && d.parsed_blocks() <= 2'001 && d.blocks().back().id == id);
  CHECK(d.line(3'999) == "- [ ] data" && d.line(4'000) == "- [x] data" && d.line(5'999) == "- [x] data");
  CHECK(d.line(6'000) == "- [ ] data" && equivalent(d) && e.history_bytes() == 2 * (1999 * 12 + 1));
  CHECK(e.undo() && !e.can_undo() && d.source() == many && equivalent(d));
  return 0;
}
