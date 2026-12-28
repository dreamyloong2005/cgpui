#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;

bool reject(Text source, std::size_t pos, Text marker) {
  Editor e;
  if (!e.reset(source) || !e.select(pos, pos) || !e.replace("a") || !e.undo()) return false;
  const auto revision = e.revision();
  return !e.toggle_marker(marker) && e.document().source() == source && !e.can_undo() &&
         e.anchor() == pos && e.head() == pos && e.revision() == revision && e.redo();
}

bool placeholder(Text source, std::size_t pos, Text marker) {
  Editor e;
  if (!e.reset(source) || !e.select(pos, pos)) return false;
  std::string with(source);
  with.insert(pos, marker).insert(pos, marker);
  const auto matches = [&](Text text, std::size_t at) {
    return e.document().source() == text && e.head() == at && e.anchor() == at;
  };
  return e.toggle_marker(marker) && matches(with, pos + marker.size()) &&
         e.toggle_marker(marker) && matches(source, pos) &&
         e.undo() && matches(with, pos + marker.size()) && e.undo() && matches(source, pos) &&
         e.redo() && e.replace("海") && e.document().source() == with.insert(pos + marker.size(), "海");
}
} // namespace

int main() {
  CHECK(reject("**a**", 1, "*"));
  CHECK(reject("**a**", 4, "*"));
  CHECK(reject("****", 2, "*"));
  CHECK(reject("[x](u)", 5, "**"));
  CHECK(reject("![x](a(b))", 7, "~~"));
  CHECK(reject("`**`", 2, "*"));
  CHECK(reject("*a b*", 3, "_")); // an unmatched opener would invalidate the surrounding italic
  CHECK(reject("x\r****\ny", 4, "**")); // would join CR and LF
  CHECK(reject("~~~\nx\n~~~", 5, "**"));
  CHECK(reject("~~~\nx\n", 6, "**"));
  CHECK(reject("", 0, "~~")); // a bare run would open a tilde fence
  CHECK(reject("# title", 0, "*"));
  CHECK(placeholder("", 0, "*"));
  CHECK(placeholder("a\r\n", 3, "**"));
  CHECK(placeholder("### title", 4, "**"));
  CHECK(placeholder("- [x] tide", 6, "*"));
  CHECK(placeholder("a [bc](u)", 4, "~~"));
  CHECK(placeholder("a|b\n---|---\na|b", 13, "*"));
  constexpr auto limit = 64 * 1024;
  std::string long_line(limit - 4, 'a');
  Editor e;
  CHECK(e.reset(long_line) && e.select(1, 0) && e.toggle_marker("**"));
  CHECK(e.document().source().size() == limit && e.undo() && e.document().source() == long_line);
  long_line += 'a';
  CHECK(reject(long_line, 1, "**"));
  CHECK(e.reset(long_line) && e.select(0, 1) && !e.toggle_marker("**") && !e.can_undo());
  return 0;
}
