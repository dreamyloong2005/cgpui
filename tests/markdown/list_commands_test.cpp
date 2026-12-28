#include "cgpui/markdown/editor.hpp"

#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::markdown;

bool same_parse(const Document& doc) {
  Document whole;
  if (!whole.reset(doc.source()) || whole.blocks().size() != doc.blocks().size() ||
      whole.line_count() != doc.line_count()) return false;
  for (std::size_t i = 0; i < doc.blocks().size(); ++i) {
    auto block = whole.blocks()[i];
    block.id = doc.blocks()[i].id;
    if (block != doc.blocks()[i]) return false;
  }
  for (std::size_t i = 0; i < doc.line_count(); ++i)
    if (whole.line(i) != doc.line(i) || whole.line_start(i) != doc.line_start(i)) return false;
  return true;
}
} // namespace

int main() {
  Editor e;
  const auto& doc = e.document();
  using Text = std::string_view;
  struct Case { Text before, after; };
  for (const auto& [before, after] : {
           Case{"   *\t[ X ] hi", "   *\t[ X ] hi\n   *\t"},
           Case{"  99.\t[X]\t完成", "  99.\t[X]\t完成\n  100.\t[ ]\t"},
           Case{"009) [x] ok", "009) [x] ok\n010) [ ] "},
           Case{"0. [x](url)", "0. [x](url)\n1. "},
           Case{"- [x]! literal", "- [x]! literal\n- "},
           Case{"+  [ ] 👩🏽‍💻", "+  [ ] 👩🏽‍💻\n+  [ ] "},
           Case{"  > >text", "  > >text\n  > >"},
           Case{"> > ", "> "}, Case{" >\t", ""}, Case{"  - [X]", ""}, Case{"9)", ""},
           Case{"prior\r\n# sub\n- abc", "prior\r\n# sub\n- abc\n- "}}) {
    CHECK(e.reset(before) && e.select(before.size(), before.size()));
    CHECK(e.continue_block() && doc.source() == after && same_parse(doc));
    CHECK(e.head() == after.size() && e.anchor() == e.head());
    CHECK(e.undo() && !e.can_undo() && doc.source() == before && e.head() == before.size());
    CHECK(e.redo() && doc.source() == after && same_parse(doc));
  }
  for (const Text text : {"not a list", "# heading", "    - indented", "1.no", "999999999. full",
                          "1000000000. too long", "~~~\n+ code", "a | b\n---|---\na | - [x]"}) {
    CHECK(e.reset(text) && e.select(text.size(), text.size()));
    CHECK(!e.continue_block() && !e.remove_block_prefix() && !e.can_undo() && doc.source() == text);
  }
  CHECK(e.reset("- [x] 🌊湾") && e.select(10, 10));
  CHECK(e.continue_block() && doc.source() == "- [x] 🌊\n- [ ] 湾" && e.head() == 17);
  CHECK(e.remove_block_prefix() && doc.source() == "- [x] 🌊\n湾" && e.head() == 11);
  CHECK(e.undo() && e.undo() && e.select(10, 6));
  CHECK(!e.continue_block() && !e.remove_block_prefix() && e.can_redo());
  CHECK(e.anchor() == 10 && e.head() == 6 && e.select(2, 2));
  CHECK(!e.continue_block() && !e.remove_block_prefix() && e.can_redo());
  CHECK(e.select(13, 13) && e.toggle_task() && doc.source() == "- [ ] 🌊湾");
  CHECK(e.reset("first\r- \nlast") && e.select(8, 8));
  CHECK(!e.continue_block() && !e.remove_block_prefix() && !e.can_undo());
  CHECK(e.reset("a | b\n---|---\nx | y") && e.select(1, 1) && e.extend_table_range(1, 0));
  CHECK(!e.continue_block() && !e.remove_block_prefix() && e.table_range() && !e.can_undo());

  // Splitting one item leaves distant IDs stable. History owns the
  // inserted prefix, not the tail of the list or a second source buffer.
  std::string many;
  for (int i = 0; i < 10'000; ++i) many += "- [X] data\r\n";
  CHECK(e.reset(many));
  const auto tail = doc.blocks().back().id;
  const auto middle = doc.line_start(5'000) + 8;
  CHECK(e.select(middle, middle) && e.continue_block() && e.history_bytes() == 8);
  CHECK(doc.blocks().size() == 10'001 && doc.blocks().back().id == tail && doc.parsed_blocks() <= 3);
  CHECK(doc.line(5'000) == "- [X] da" && doc.line(5'001) == "- [ ] ta" && same_parse(doc));
  CHECK(e.undo() && doc.source() == many && doc.blocks().back().id == tail && same_parse(doc));
  return 0;
}
