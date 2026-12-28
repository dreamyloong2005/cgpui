#include "cgpui/markdown/editor.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;

bool equivalent(const Document& doc, Text expected) {
  Document fresh;
  CHECK(doc.source() == expected && fresh.reset(expected));
  CHECK(doc.blocks().size() == fresh.blocks().size() && doc.line_count() == fresh.line_count());
  for (std::size_t i = 0; i < doc.blocks().size(); ++i) {
    auto block = fresh.blocks()[i];
    block.id = doc.blocks()[i].id;
    CHECK(block.id && block == doc.blocks()[i]);
  }
  for (std::size_t i = 0; i < doc.line_count(); ++i)
    CHECK(doc.line_start(i) == fresh.line_start(i) && doc.line(i) == fresh.line(i));
  return true;
}

bool selection() {
  constexpr Text source = "# top\r\n> 海👩🏽‍💻\r\n\n- שלום bay\r# tail\n";
  constexpr Text wrapped = "# top\r\n```\r\n> 海👩🏽‍💻\r\n\n- שלום bay\r```\r# tail\n";
  Editor e;
  const auto& d = e.document();
  const auto left = source.find("👩"), right = source.find("# tail");
  CHECK(e.reset(source) && e.select(right, left));
  const auto tail = d.blocks().back().id;
  const auto check = [&](bool fenced) {
    const auto shift = fenced ? 5u : 0u;
    CHECK(e.anchor() == right + shift && e.head() == left + shift);
    CHECK(d.source().substr(e.head(), right - left) == source.substr(left, right - left));
    CHECK(e.anchor() == d.line_start(fenced ? 5 : 4));
    CHECK(d.blocks().size() >= 3 && d.blocks().back().id == tail && d.blocks().back().kind == BlockKind::heading);
    CHECK(d.blocks()[1].kind == (fenced ? BlockKind::fence : BlockKind::quote));
    return equivalent(d, fenced ? wrapped : source);
  };
  CHECK(e.toggle_code_fence() && check(true));
  CHECK(e.undo() && !e.can_undo() && check(false) && e.redo() && check(true));
  CHECK(e.toggle_code_fence() && check(false));
  CHECK(e.undo() && check(true) && e.redo() && check(false) && !e.can_redo());

  // Opening and closing markers need not have identical lengths or indentation.
  constexpr Text labeled = "  ~~~~cpp\r  中文\r\nabc\n   ~~~~~ \t\r\n# tail";
  CHECK(e.reset(labeled) && e.select(labeled.find("中"), labeled.find("abc") + 1));
  CHECK(e.toggle_code_fence() && equivalent(d, "  中文\r\nabc\r\n# tail"));
  CHECK(e.anchor() == 2 && e.head() == d.line_start(1) + 1);
  CHECK(e.undo() && equivalent(d, labeled) && e.anchor() == labeled.find("中"));

  // An unterminated line borrows the previous break, or LF without one.
  CHECK(e.reset("a\r\nlast") && e.select(5, 5) && e.toggle_code_fence());
  CHECK(e.anchor() == 10 && e.head() == 10 && equivalent(d, "a\r\n```\r\nlast\r\n```"));
  CHECK(e.toggle_code_fence() && e.head() == 5 && equivalent(d, "a\r\nlast"));
  CHECK(e.reset("one") && e.select(3, 3) && e.toggle_code_fence());
  CHECK(e.head() == 7 && equivalent(d, "```\none\n```") && e.undo() && e.head() == 3);
  return true;
}

bool rejected() {
  Editor e;
  const auto& d = e.document();
  const auto reject = [&](Text source, std::size_t anchor, std::size_t head) {
    CHECK(e.reset(source) && e.replace("x") && e.undo() && e.select(anchor, head));
    const auto revision = e.revision();
    const std::vector<Block> blocks(d.blocks().begin(), d.blocks().end());
    CHECK(!e.toggle_code_fence() && e.revision() == revision && std::ranges::equal(blocks, d.blocks()));
    CHECK(d.source() == source && e.anchor() == anchor && e.head() == head && e.history_bytes() == 1);
    CHECK(!e.can_undo() && e.can_redo() && e.redo() && d.source().starts_with('x'));
    CHECK(e.undo() && equivalent(d, source));
    return true;
  };
  for (Text source : {"x\n```\ny\n```", "~~~\nx\n~~~\ny", "~~~\nx\n~~~\n~~~\ny\n~~~",
                      "left\nA|B\n---|---\na|b\nright"})
    CHECK(reject(source, source.size(), 0));
  for (Text source : {"```cpp\nbody", "~~~~\nx\n~~~\n", "```\n"})
    CHECK(reject(source, source.size(), source.size()));
  CHECK(reject("~~~\n   ```cpp\n~~~", 4, 4)); // exposes an opener
  CHECK(reject("p\r```\n\n```\n# end", 6, 6)); // would silently coalesce CR + LF
  CHECK(reject("```\nx\r\r```\n# end", 4, 4));
  CHECK(reject("A|B\n---|---\na|b", 12, 12));
  CHECK(e.reset("A|B\n---|---\na|b") && e.extend_table_range(1, 0) && e.extend_table_range(0, 1));
  const auto range = e.table_range();
  CHECK(range && !e.toggle_code_fence() && e.table_range() == range && !e.can_undo());
  return true;
}

bool roundtrips() {
  Editor e;
  const auto& doc = e.document();
  // Every legal pair of stops, including collapsed carets, empty last
  // lines, code-span delimiters and selections ending on a line start.
  for (Text original : {"", "\r", "a\r\n", "a\r\r\nb\n\nc", "\n\n", "`x`\n海e\u0301\r\n# t"}) {
    for (std::size_t a = 0; a <= original.size(); ++a) {
      for (std::size_t b = 0; b <= original.size(); ++b) {
        CHECK(e.reset(original));
        if (!e.select(a, b)) continue;
        const auto [left, right] = std::minmax(a, b);
        const auto selected = original.substr(left, right - left);
        CHECK(e.toggle_code_fence());
        CHECK(doc.source().substr(std::min(e.anchor(), e.head()), selected.size()) == selected);
        CHECK((a < b) == (e.anchor() < e.head()) && (a == b) == (e.anchor() == e.head()));
        CHECK(e.toggle_code_fence() && equivalent(doc, original) && e.anchor() == a && e.head() == b);
        CHECK(e.undo() && e.undo() && equivalent(doc, original) && !e.can_undo());
      }
    }
  }
  return true;
}

bool budget() {
  constexpr auto limit = 16u * 1024 * 1024;
  // Count the replaced range, not the entire file or only the selected byte.
  std::string source = "# h\n";
  source.append(limit - 8, 'a').append("\n# tail");
  Editor e;
  const auto& d = e.document();
  CHECK(e.reset(source) && e.select(4, 5) && e.toggle_code_fence());
  CHECK(d.source().size() == source.size() + 8 && e.toggle_code_fence() && d.source() == source);
  source.insert(4, 1, 'a');
  CHECK(e.reset(source) && e.select(4, 5) && !e.toggle_code_fence() && !e.can_undo());
  CHECK(d.source() == source);
  source.insert(source.find('\n', 4), "\n```").insert(4, "```\n");
  CHECK(e.reset(source) && e.select(8, 9) && !e.toggle_code_fence() && !e.can_undo());
  CHECK(d.source() == source);
  return true;
}
} // namespace

int main() { return selection() && rejected() && roundtrips() && budget() ? 0 : 1; }
