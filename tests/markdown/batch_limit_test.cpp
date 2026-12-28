#include "cgpui/markdown/editor.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;
using View = std::string_view;
constexpr std::size_t budget = 16 * 1024 * 1024;

// The prefix and suffix put the full document over budget even in
// accepted cases. The Q in the suffix is not a whole grapheme.
constexpr View prefix = "# title\n", suffix = "# tail Q\u0301";

std::string sample(View marker, std::size_t gap) {
  std::string text;
  text.reserve(budget + 64);
  text.append(prefix).append(marker).append(gap, 'a').append("\r\n").append(marker);
  text.append("end\n").append(suffix);
  return text;
}

bool batch(bool search, bool grow, bool extra) {
  const View before = search ? "Q" : grow ? "" : "> ";
  const View after = search ? (grow ? "xy" : "") : grow ? "> " : "";
  // Count from the beginning of the first change through the end of
  // the last, including CRLF but not the remaining bytes of that line.
  const auto gap = budget + extra - 2 * std::max(before.size(), after.size()) - 2;
  const auto source = sample(before, gap);
  const auto anchor = source.size() - suffix.size(), head = prefix.size();
  Editor editor;
  const auto& doc = editor.document();
  CHECK(editor.reset(source) && editor.select(2, 3) && editor.replace("T") && editor.undo());
  CHECK(editor.select(anchor, head));
  const auto revision = editor.revision();
  const std::vector<Block> blocks(doc.blocks().begin(), doc.blocks().end());
  if (search) {
    // Borrow the needle from the document itself. Deleting two tiny
    // matches can leave a small enough result but an oversized undo.
    const auto count = editor.replace_all(doc.source().substr(head, 1), after);
    CHECK(count == (extra ? 0u : 2u));
  } else {
    CHECK(editor.quote_lines(grow ? 1 : -1) == !extra);
  }
  if (extra) {
    CHECK(doc.source() == source && std::ranges::equal(doc.blocks(), blocks));
    CHECK(editor.revision() == revision && editor.history_bytes() == 2);
    CHECK(editor.anchor() == anchor && editor.head() == head);
    CHECK(!editor.can_undo() && editor.can_redo() && editor.redo());
    CHECK(doc.source().starts_with("# Title\n") && editor.undo() && doc.source() == source);
    return true;
  }
  CHECK(doc.source() == sample(after, gap) && doc.blocks().back().id == blocks.back().id);
  CHECK(editor.can_undo() && !editor.can_redo());
  if (search) {
    const auto caret = head + gap + 2 + 2 * after.size();
    CHECK(editor.anchor() == caret && editor.head() == caret);
  } else {
    CHECK(editor.anchor() == doc.source().size() - suffix.size() && editor.head() == head + after.size());
  }
  CHECK(editor.undo() && !editor.can_undo() && doc.source() == source);
  CHECK(editor.anchor() == anchor && editor.head() == head);
  CHECK(editor.redo() && doc.source() == sample(after, gap));
  return true;
}

bool rectangle() {
  // TSV counts complete physical rows, including the skipped delimiter
  // and the final CRLF. Keep a reversed rectangle and pending redo when
  // only the reconstructed span would exceed the smaller 1 MiB limit.
  constexpr std::size_t limit = 1024 * 1024;
  std::string text = "AA|B\r\n---|---\nxx|";
  const auto body = text.find("xx");
  text.append(limit - text.size() - 2, 'y').append("\r\n# tail");
  Editor editor;
  const auto& doc = editor.document();
  CHECK(editor.reset(text) && editor.select(body, body) && editor.extend_table_range(-1, 0));
  const auto range = editor.table_range();
  CHECK(range && range->anchor_row == 1 && !range->head_row && editor.copy_table_range() == "AA\nxx");
  CHECK(editor.paste_table_range("zz") && editor.copy_table_range() == "zz\nzz" && editor.undo());
  const auto revision = editor.revision();
  CHECK(!editor.paste_table_range("ABC\nxy") && editor.revision() == revision);
  CHECK(doc.source() == text && editor.table_range() == range && !editor.anchor() && editor.head() == 2);
  CHECK(!editor.can_undo() && editor.redo() && editor.copy_table_range() == "zz\nzz");

  // Shrinking the two fields would fit, but the original span is one
  // byte too long. Neither extending nor pasting may change the target.
  text.insert(limit - 2, 1, 'y');
  CHECK(editor.reset(text) && editor.select(2, 0));
  CHECK(!editor.extend_table_range(1, 0) && !editor.paste_table_range("a\nb"));
  CHECK(!editor.table_range() && editor.anchor() == 2 && !editor.head());
  CHECK(doc.source() == text && !editor.can_undo());
  return true;
}
} // namespace

int main() {
  if (!rectangle()) return 1;
  for (bool search : {false, true})
    for (bool grow : {false, true})
      for (bool extra : {false, true})
        if (!batch(search, grow, extra)) {
          std::cerr << "search=" << search << " grow=" << grow << " extra=" << extra << '\n';
          return 1;
        }
  return 0;
}
