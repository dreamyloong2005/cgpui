#include "cgpui/markdown/document.hpp"

#include <algorithm>
#include <iostream>
#include <iterator>
#include <limits>
#include <random>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::markdown;

// Scan forwards by whole lines, independently of the incremental offsets.
bool verify(const Document& doc, std::string_view text) {
  if (doc.source() != text) return false;
  std::size_t row = 0, start = 0;
  for (;;) {
    const auto end = std::min(text.size(), text.find_first_of("\r\n", start));
    if (doc.line_start(row) != start || doc.line(row) != text.substr(start, end - start))
      return false;
    const auto next = end == text.size() ? end :
        end + (text.substr(end).starts_with("\r\n") ? 2 : 1);
    for (auto byte = start; byte < next; ++byte)
      if (doc.line_at(byte) != row) return false;
    if (end == text.size()) break;
    start = next;
    ++row;
  }
  const auto past = std::numeric_limits<std::size_t>::max();
  if (doc.line_count() != row + 1 || doc.line_at(text.size()) != row ||
      doc.line_at(past) != row || doc.line_start(past) != text.size() ||
      !doc.line(past).empty() || !doc.line(row + 1).empty()) return false;
  for (const auto& block : doc.blocks()) {
    if (doc.block_at(block.begin) != block || doc.block_at(block.end - 1) != block)
      return false;
  }
  return !doc.block_at(text.size()) && !doc.block_at(past);
}
} // namespace

int main() {
  Document doc;
  CHECK(verify(doc, ""));
  for (const auto* text : {"\n", "\r", "\r\n", "\r\r\n", "\n\r\n\n", "# x\n\r中文\n🙂",
                           "x\r\n# y\r\n> z\r", "```\n中文\n```\n"}) {
    CHECK(doc.reset(text) && verify(doc, text));
  }
  CHECK(doc.reset("a\r\nb") && doc.line_at(2) == 0 && doc.line_start(1) == 3);
  CHECK(doc.replace(2, 2, "x") && verify(doc, "a\rx\nb"));
  CHECK(doc.replace(2, 3, "") && verify(doc, "a\r\nb"));
  CHECK(doc.replace(2, 3, "") && verify(doc, "a\rb"));
  CHECK(doc.replace(2, 2, "\n") && verify(doc, "a\r\nb"));
  CHECK(doc.replace(1, 2, "") && verify(doc, "a\nb"));
  CHECK(doc.replace(1, 1, "\r") && verify(doc, "a\r\nb"));
  CHECK(doc.replace(0, 4, "甲\n") && verify(doc, "甲\n"));
  CHECK(!doc.replace(1, 1, "\r") && verify(doc, "甲\n"));
  CHECK(!doc.reset("\x80") && verify(doc, "甲\n"));
  CHECK(doc.replace(0, 4, {}) && verify(doc, ""));

  std::mt19937 rng(0x1ee7);
  constexpr std::string_view edits[]{"", "x", "段落", "🐝", "\r\n", "\r", "\n", "\n\r",
                                     "A\r", "\nB", "é", "é\r\n\n", "# title\r", "\r\r\n"};
  std::string source = "# Hello\r\n\r\n欢迎\n";
  CHECK(doc.reset(source));
  for (int i = 0; i < 5000; ++i) {
    const auto boundary = [&](std::size_t offset) {
      while (offset < source.size() && (source[offset] & 0xc0) == 0x80) ++offset;
      return offset;
    };
    const auto begin = boundary(rng() % (source.size() + 1));
    const auto end = boundary(std::min(source.size(), begin + rng() % 6));
    const auto edit = edits[rng() % std::size(edits)];
    CHECK(doc.replace(begin, end, edit));
    source.replace(begin, end - begin, edit);
    CHECK(verify(doc, source));
  }
  return 0;
}
