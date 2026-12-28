#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;

bool matches(const Document& doc, std::string_view expected) {
  Document fresh;
  CHECK(doc.source() == expected && fresh.reset(expected));
  CHECK(doc.blocks().size() == fresh.blocks().size() && doc.line_count() == fresh.line_count());
  for (std::size_t i = 0; i < doc.blocks().size(); ++i) {
    const auto a = doc.blocks()[i], b = fresh.blocks()[i];
    CHECK(a.id && a.kind == b.kind && a.begin == b.begin && a.end == b.end);
    CHECK(doc.block_at(b.begin) == a && doc.block_at(b.end - 1) == a);
  }
  for (std::size_t i = 0; i < doc.line_count(); ++i)
    CHECK(doc.line_start(i) == fresh.line_start(i) && doc.line(i) == fresh.line(i));
  for (std::size_t at = 0; at <= expected.size(); ++at)
    CHECK(doc.line_at(at) == fresh.line_at(at));
  CHECK(!doc.block_at(expected.size()));
  return true;
}

bool middle_rows() {
  const std::string text = "# intro\na|b\r\n---|---\nx|1\ry|2\r\nz|3\nw|4\r\n# end";
  Editor editor;
  const auto& doc = editor.document();
  CHECK(editor.reset(text) && doc.blocks().size() == 3);
  const auto intro = doc.blocks().front();
  const auto tail = doc.blocks().back().id;
  auto id = doc.blocks()[1].id;
  const auto local = [&](std::string_view expected) {
    CHECK(matches(doc, expected) && doc.blocks().size() == 3);
    CHECK(doc.parsed_blocks() == 1);
    CHECK(doc.blocks().front() == intro && doc.blocks().back().id == tail);
    CHECK(doc.blocks()[1].kind == BlockKind::table && doc.blocks()[1].id != id);
    id = doc.blocks()[1].id;
    return true;
  };
  const auto y = text.find("y|2"), z = text.find("z|3"), w = text.find("w|4");
  // The old suffix began on a line boundary. It may now be the
  // interior of the changed row, not the point to stop validating.
  CHECK(editor.select(y, y) && editor.replace("开"));
  CHECK(local(std::string(text).insert(y, "开")) && editor.undo() && local(text));
  CHECK(editor.select(z, y + 1) && editor.replace("x|"));
  CHECK(local(std::string(text).replace(y + 1, z - y - 1, "x|")) && editor.undo() && local(text));
  CHECK(editor.select(y, y) && editor.insert_table_row());
  const auto inserted = std::string(text).insert(z, "|   |   |\r\n");
  CHECK(local(inserted) && editor.undo() && local(text) && editor.redo() && local(inserted));
  CHECK(editor.remove_table_row() && local(text));
  CHECK(editor.undo() && local(inserted) && editor.redo() && local(text));

  // A reversed ordinary selection spans two rows. Matching bytes at
  // both ends narrow the splice to the interior of the changed rows.
  CHECK(editor.select(w, y) && editor.replace("y|海\n新|5\rz|6\n"));
  const auto changed = std::string(text).replace(y, w - y, "y|海\n新|5\rz|6\n");
  CHECK(local(changed) && editor.undo() && local(text));
  CHECK(editor.anchor() == w && editor.head() == y && editor.redo() && local(changed));
  return true;
}

bool seams(std::string_view tail) {
  std::string text = "# p\na|b\r---|---\rx|1\r\ny|2\nz|3";
  text += tail;
  Document doc;
  CHECK(doc.reset(text) && doc.blocks()[1].kind == BlockKind::table);
  // Try every byte range from the header through EOF, including CRLF
  // interiors. A splice may join breaks, expose a suffix or end the
  // table early even when the first and last inserted rows are valid.
  constexpr std::string_view inserts[]{
      "", "\r", "\n", "\r\n", "|", "u|4\r\nv|5\n", "u|4\n# stop|x\nv|5\n",
      "u|4\nx\\|1\rv|5", "a|b\n---|---\n", "~~~|x\n", "\n\n"};
  for (auto begin = text.find("a|b"); begin <= text.size(); ++begin) {
    for (auto end = begin; end <= text.size(); ++end) {
      for (const auto insert : inserts) {
        auto expected = text;
        expected.replace(begin, end - begin, insert);
        if (!doc.replace(begin, end, insert) || !matches(doc, expected) ||
            !doc.replace(begin, begin + insert.size(), std::string_view(text).substr(begin, end - begin)) ||
            !matches(doc, text)) {
          std::cerr << "tail=" << tail.size() << " range=[" << begin << ',' << end
                    << ") insert=[" << insert << "]\n";
          return false;
        }
      }
    }
  }
  return true;
}
} // namespace

int main() {
  return seams("") && seams("\r\n") && seams("\r# t\n") && seams("\n\nq|4") && middle_rows() ? 0 : 1;
}
