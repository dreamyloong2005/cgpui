#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;

bool same(const Document& actual, const Document& full) {
  if (actual.source() != full.source() || actual.line_count() != full.line_count() ||
      actual.blocks().size() != full.blocks().size()) return false;
  for (std::size_t i = 0; i < full.line_count(); ++i)
    if (actual.line_start(i) != full.line_start(i)) return false;
  for (std::size_t i = 0; i < full.blocks().size(); ++i) {
    auto expected = full.blocks()[i];
    expected.id = actual.blocks()[i].id;
    if (!expected.id || actual.blocks()[i] != expected) return false;
  }
  return true;
}

BlockKind kind(const Document& doc, std::size_t row) {
  const auto block = doc.block_at(doc.line_start(row));
  return block ? block->kind : BlockKind::blank;
}

// Independent oracle: build the requested plain text from known bodies.
// A full parse must preserve each outside row's type. Only a paragraph
// or a blank is legal at the two demoted rows.
bool safe(const Document& before, const Document& after, std::size_t first) {
  if (before.line_count() != after.line_count()) return false;
  for (std::size_t row = 0; row < before.line_count(); ++row) {
    const auto now = kind(after, row);
    if (row == first || row == first + 1) {
      if (now != BlockKind::blank && now != BlockKind::paragraph) return false;
    } else if (now != kind(before, row)) return false;
  }
  return true;
}

bool replay(std::string prefix, Text first, Text second, std::string suffix, Text br, bool reverse,
            std::size_t& accepted) {
  const auto pair = "## " + std::string(first) + " ###" + std::string(br) + "# " + std::string(second);
  const auto initial = prefix + pair + suffix;
  const auto expected = prefix + std::string(first) + std::string(br) + std::string(second) + suffix;
  Editor e;
  Document before, after;
  if (!before.reset(initial) || !after.reset(expected) || !e.reset(initial)) return false;
  const auto a = prefix.size(), b = a + pair.size();
  const auto row = before.line_at(a);
  if (kind(before, row) != BlockKind::heading || kind(before, row + 1) != BlockKind::heading ||
      !e.select(reverse ? b : a, reverse ? a : b)) return false;
  const auto ok = safe(before, after, row);
  const auto rev = e.revision();
  if (e.set_heading(0) != ok) return false;
  if (!ok)
    return same(e.document(), before) && e.revision() == rev && !e.can_undo() &&
           e.head() == (reverse ? a : b) && e.anchor() == (reverse ? b : a);
  ++accepted;
  const auto end = expected.size() - suffix.size();
  const auto matches = [&] {
    return same(e.document(), after) && e.head() == (reverse ? a : end) &&
           e.anchor() == (reverse ? end : a);
  };
  return matches() && e.revision() == rev + 1 && e.undo() && !e.can_undo() &&
         same(e.document(), before) && e.anchor() == (reverse ? b : a) &&
         e.head() == (reverse ? a : b) && e.redo() && !e.can_redo() && matches();
}
} // namespace

int main() {
  std::size_t total = 0, accepted = 0;
  constexpr Text bodies[]{"", "hello", "中", "C#", "A|B", "a\\|b", "|a|", "---|---",
                          "|:---|", "~~~cpp", "1) item", "> quote", "# sub", "[x](url)"};
  for (const char* prefix : {"", "prev\r", "A|B\n", "A|B\n---|---\n", "- a\n    - b|c\n"})
    for (const char* suffix : {"", "\nnext", "\r\n---|---", "\n|---|", "\n> end"})
      for (Text a : bodies)
        for (Text b : bodies)
          for (Text br : {"\r", "\r\n", "\n"})
            for (bool reverse : {false, true}) {
              ++total;
              if (!replay(prefix, a, b, suffix, br, reverse, accepted)) {
                std::cerr << "case=" << total << " prefix=[" << prefix << "] first=[" << a
                          << "] second=[" << b << "] suffix=[" << suffix << "] reverse=" << reverse << '\n';
                return 1;
              }
            }
  std::cout << "heading demotions=" << total << " accepted=" << accepted << " refused=" << total - accepted << '\n';
  return !accepted || accepted == total ? 2 : 0;
}
