#include "cgpui/markdown/editor.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;

bool changes() {
  Editor e;
  const auto& doc = e.document();
  constexpr Text input = "a\r\n  ###\t **中👩🏽‍💻**\t###  \n\t\r  [שלום](x)\r\n# next";
  constexpr Text title = "a\r\n  #####\t **中👩🏽‍💻**\t###  \n\t\r  ##### [שלום](x)\r\n# next";
  constexpr Text plain = "a\r\n  **中👩🏽‍💻**  \n\t\r  [שלום](x)\r\n# next";
  CHECK(e.reset(input) && e.select(input.find("# next"), input.find("👩")));
  const auto tail = doc.blocks().back().id;
  const auto matches = [&](Text s) {
    return doc.source() == s && e.anchor() == s.find("# next") && e.head() == s.find("👩") &&
           doc.blocks().back().id == tail;
  };
  CHECK(e.set_heading(5) && matches(title) && e.set_heading(0) && matches(plain));
  CHECK(e.undo() && matches(title) && e.undo() && matches(input) && !e.can_undo());
  CHECK(e.redo() && matches(title) && e.redo() && matches(plain) && !e.can_redo());
  CHECK(e.reset("### note ### ") && e.select(11, 2) && e.set_heading(0));
  CHECK(doc.source() == "note " && e.anchor() == 4 && e.head() == 0);
  CHECK(e.undo() && e.anchor() == 11 && e.head() == 2);
  CHECK(e.reset("C#\r\nA \\###\n#not a title") && e.select(0, doc.source().size()));
  CHECK(e.cycle_heading() && doc.source() == "# C#\r\n# A \\###\n# #not a title");
  CHECK(e.anchor() == 2 && e.head() == doc.source().size());
  CHECK(e.set_heading(0) && doc.source() == "C#\r\nA \\###\n#not a title");
  CHECK(e.reset("") && e.cycle_heading() && e.anchor() == 2 && e.head() == 2);
  CHECK(e.replace("海") && doc.source() == "# 海" && e.undo() && e.undo() && doc.source().empty());
  CHECK(e.reset("~~~\n~~~\r\n") && e.select(9, 9) && e.set_heading(6));
  CHECK(doc.source() == "~~~\n~~~\r\n###### " && e.head() == 16 && e.cycle_heading());
  CHECK(doc.source() == "~~~\n~~~\r\n" && e.head() == 9);
  CHECK(e.reset("# left | right\nnext") && e.set_heading(0));
  CHECK(doc.source() == "left | right\nnext" && doc.blocks().size() == 1);
  CHECK(e.reset("A|B\n---|---\n# a\\|b") && e.find("a") && e.set_heading(0));
  CHECK(doc.blocks().size() == 2 && doc.blocks().back().kind == BlockKind::paragraph);
  CHECK(e.reset("a\r\n# title") && !e.finish_heading());
  CHECK(e.find("title") && !e.finish_heading() && !e.can_undo());
  CHECK(e.select(6, 6) && e.finish_heading() && doc.source() == "a\r\n# title\r\n");
  CHECK(e.head() == doc.source().size() && e.undo() && e.head() == 6 && e.redo());
  CHECK(e.head() == doc.source().size() && !e.finish_heading());
  return true;
}

bool rejected() {
  Editor e;
  const auto& doc = e.document();
  const auto reject = [&](Text input, unsigned level, std::size_t start = 0) {
    CHECK(e.reset(input) && e.replace("x") && e.undo() && e.select(input.size(), start));
    const auto revision = e.revision();
    const std::vector<Block> before(doc.blocks().begin(), doc.blocks().end());
    CHECK(!e.set_heading(level) && doc.source() == input && e.revision() == revision);
    CHECK(std::ranges::equal(doc.blocks(), before) && e.anchor() == input.size() && e.head() == start);
    CHECK(!e.can_undo() && e.history_bytes() == 1 && e.can_redo() && e.redo());
    return true;
  };
  CHECK(reject("### body", 3) && reject("a", 7) && reject("a", 0));
  for (Text bad : {"a\n\ttext", "    too deep", "a\ntext ###  ", "#######", "a\n- b",
                   "a\n> b", "a\n~~~cpp\nbody", "a\nA|B\n---|---", " \t\n\t"})
    CHECK(reject(bad, 2));
  for (Text bad : {"# x\n# - item", "# > quoted", "# ### nested", "# ~~~cpp\nbody",
                   "# 1. numbered", "a\r#\nb", "# x\n# A|B\n---|---", "A|B\n# ---|---",
                   "# A|B\n# ---|---", "# |A|\n# |:---:|", "# x\n# * y"})
    CHECK(reject(bad, 0));
  CHECK(reject("A|B\n---|---\n# |one|", 0, 12));
  constexpr Text deep = "- parent\n    - A | B\n# ---|---";
  CHECK(reject(deep, 0, deep.find('#')));
  CHECK(reject("~~~\n", 3, 4));
  CHECK(e.reset("A|B\n---|---\nx|y") && e.select_table_range(doc.source().size()));
  const auto range = e.table_range();
  CHECK(range && !e.set_heading(1) && !e.cycle_heading() && e.table_range() == range);
  return true;
}

bool bounds() {
  Editor e;
  const auto& doc = e.document();
  constexpr auto limit = 16 * 1024 * 1024;
  std::string source(limit - 7, 'A');
  CHECK(e.reset(source) && e.set_heading(6) && doc.source().size() == limit);
  CHECK(e.history_bytes() == 7 && e.undo() && e.head() == 0 && doc.source() == source);
  source.push_back('x');
  CHECK(e.reset(source) && !e.set_heading(6) && !e.can_undo() && doc.source() == source);
  source.insert(0, "###### ");
  CHECK(e.reset(source) && !e.set_heading(0) && !e.can_undo() && doc.source() == source);
  std::string book;
  for (int i = 0; i < 10'000; ++i) book += "# a\n";
  CHECK(e.reset(book) && e.select(doc.line_start(5001), doc.line_start(4999) + 2));
  const auto tail = doc.blocks().back().id;
  CHECK(e.cycle_heading() && doc.parsed_blocks() <= 3 && e.history_bytes() < 20);
  CHECK(doc.line(4999) == "## a" && doc.line(5000) == "## a" && doc.line(5001) == "# a");
  CHECK(e.undo() && doc.source() == book && doc.parsed_blocks() <= 3 && doc.blocks().back().id == tail);
  return true;
}
} // namespace

int main() { return changes() && rejected() && bounds() ? 0 : 1; }
