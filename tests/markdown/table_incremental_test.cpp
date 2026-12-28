#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;

bool matches(const Document& doc, std::string_view source) {
  Document fresh;
  CHECK(doc.source() == source && fresh.reset(source));
  CHECK(doc.blocks().size() == fresh.blocks().size() && doc.line_count() == fresh.line_count());
  for (std::size_t i = 0; i < doc.blocks().size(); ++i) {
    const auto a = doc.blocks()[i], b = fresh.blocks()[i];
    CHECK(a.id && a.kind == b.kind && a.begin == b.begin && a.end == b.end);
    CHECK(doc.block_at(a.begin) == a && doc.block_at(a.end - 1) == a);
  }
  for (std::size_t i = 0; i < doc.line_count(); ++i) {
    CHECK(doc.line_start(i) == fresh.line_start(i) && doc.line(i) == fresh.line(i));
    CHECK(doc.line_at(fresh.line_start(i)) == i);
  }
  CHECK(!doc.block_at(source.size()) && doc.line_at(source.size()) == fresh.line_at(source.size()));
  return true;
}

bool edit(Editor& editor, std::size_t at, std::size_t length, std::string_view replacement) {
  const auto& doc = editor.document();
  const std::string before(doc.source());
  auto after = before;
  after.replace(at, length, replacement);
  const auto prefix = doc.blocks().front();
  const auto tail = doc.blocks().back().id;
  auto table = doc.blocks()[1].id;
  const auto local = [&](std::string_view expected) {
    CHECK(matches(doc, expected));
    CHECK(doc.parsed_blocks() == 1 && doc.blocks().front() == prefix);
    CHECK(doc.blocks()[1].kind == BlockKind::table && doc.blocks()[1].id != table);
    if (doc.blocks().size() > 2) CHECK(doc.blocks().back().id == tail);
    table = doc.blocks()[1].id;
    return true;
  };
  CHECK(editor.select(at + length, at) && editor.replace(replacement) && local(after));
  CHECK(editor.anchor() == at + replacement.size() && editor.head() == editor.anchor());
  CHECK(editor.undo() && local(before) && editor.anchor() == at + length && editor.head() == at);
  CHECK(editor.redo() && local(after));
  return true;
}

bool long_table(std::size_t rows, bool suffix) {
  std::string text = "# intro\nleft|right\r\n---|---\r";
  for (std::size_t i = 0; i < rows; ++i) {
    if (i) text += i % 3 == 0 ? "\r" : i % 3 == 1 ? "\r\n" : "\n";
    text += "a|中";
  }
  if (suffix) text += "\r\n# end\n";

  Editor editor;
  const auto& doc = editor.document();
  CHECK(editor.reset(text) && doc.blocks().size() == (suffix ? 3u : 2u));
  CHECK(doc.blocks()[1].kind == BlockKind::table);
  CHECK(edit(editor, doc.line_start(3), 1, "b"));
  // 中 and 丰 share two leading UTF-8 bytes. The narrowed diff can
  // start inside a code point even though the user's selection cannot.
  const auto middle = doc.line_start(3 + rows / 2);
  CHECK(edit(editor, middle + 2, 3, "丰"));
  CHECK(edit(editor, middle, 1, "new|列"));
  const auto last = doc.line_start(2 + rows);
  CHECK(edit(editor, last + 2, 3, "x"));
  CHECK(edit(editor, last + 3, 0, "海"));
  return true;
}

bool structural() {
  const std::string text = "# intro\na|b\n---|---\r\nfirst|1\rmid|2\nlast|3\r\n# end\n";
  const auto mid = text.find("mid");
  const auto crlf = text.find("\r\n", mid);
  const auto splice = [&](std::size_t pos, std::size_t length, std::string_view insert) {
    auto expected = text;
    expected.replace(pos, length, insert);
    Document doc;
    CHECK(doc.reset(text) && doc.replace(pos, pos + length, insert));
    CHECK(matches(doc, expected));
    CHECK(doc.replace(pos, pos + insert.size(), text.substr(pos, length)));
    CHECK(matches(doc, text));
    return true;
  };
  for (const auto* row : {"# title|x", "   - task|x", "1. row|x", "> q|x", "~~~|x",
                          "mid\\|2", "mid\\\\|2", "|", "   ", "", "x|y\n# stop", "a|b\rc|d"})
    CHECK(splice(mid, 5, row));
  CHECK(splice(text.find("a|b") + 1, 1, "")); // Header width no longer matches.
  CHECK(splice(text.find("---"), 1, "x"));
  CHECK(splice(mid + 4, 3, "x")); // Join across LF.
  CHECK(splice(crlf + 1, 0, "extra")); // Document permits splitting a CRLF.
  CHECK(splice(crlf, 1, ""));
  CHECK(splice(crlf + 1, 1, ""));
  CHECK(splice(crlf + 2, 0, "extra|4\n"));
  return true;
}
} // namespace

int main() {
  return structural() && long_table(10'000, true) && long_table(100'000, false) ? 0 : 1;
}
