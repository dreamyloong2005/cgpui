#include "cgpui/markdown/editor.hpp"

#include <algorithm>
#include <iostream>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;

bool edit(Text source, Text selected, Text expected, Text inside) {
  const auto left = source.find(selected), right = left + selected.size();
  const auto pos = expected.find(inside);
  Editor e;
  if (left == Text::npos || pos == Text::npos || !e.reset(source) || !e.select(right, left)) return false;
  if (!e.toggle_marker("**") || e.document().source() != expected ||
      e.head() != pos || e.anchor() != pos + inside.size()) {
    std::cerr << '[' << e.document().source() << "] " << e.head() << ':' << e.anchor()
              << " expected " << pos << ':' << pos + inside.size() << '\n';
    return false;
  }
  return e.undo() && !e.can_undo() && e.document().source() == source && e.head() == left && e.anchor() == right &&
         e.redo() && e.document().source() == expected && e.head() == pos && e.anchor() == pos + inside.size();
}

bool refuse(Text text, Text selected) {
  Editor e;
  const auto a = text.find(selected), b = a + selected.size();
  if (a == Text::npos || !e.reset(text) || !e.select(b, a) || !e.replace("draft") || !e.undo()) return false;
  const auto revision = e.revision(), bytes = e.history_bytes();
  return !e.toggle_marker("**") && e.revision() == revision && e.history_bytes() == bytes &&
         e.document().source() == text && e.anchor() == b && e.head() == a &&
         !e.can_undo() && e.can_redo() && e.redo();
}

bool budget(bool remove, bool extra) {
  constexpr auto limit = 16 * 1024 * 1024;
  // Every intervening line is blank. The budget nevertheless includes
  // all gaps, but neither the first nor last unselected block.
  std::string gap = "\r\n";
  const auto size = limit - 10 + extra;
  while (gap.size() < size) {
    gap.append(std::min<std::size_t>(65535, size - gap.size() - 1), ' ');
    gap += '\n';
  }
  const auto plain = "x" + gap + "y", strong = "**x**" + gap + "**y**";
  const auto& before = remove ? strong : plain;
  const auto& after = remove ? plain : strong;
  const auto source = "# outside\n" + before + "\n# tail";
  if (extra) return refuse(source, before);
  return edit(source, before, "# outside\n" + after + "\n# tail", remove ? plain : "x**" + gap + "**y");
}
} // namespace

int main() {
  CHECK(edit("a\r\n# b\r\n~~~", "a\r\n# b\r\n", "**a**\r\n# **b**\r\n~~~", "a**\r\n# **b**\r\n"));
  CHECK(edit("a\n> \r- [x] \n# ###\nb", "a\n> \r- [x] \n# ###\n",
             "**a**\n> \r- [x] \n# ###\nb", "a**\n> \r- [x] \n# ###\n"));
  CHECK(edit("**a**\nraw\n__c__", "**a**\nraw\n__c__", "**a**\n**raw**\n__c__", "**a**\n**raw**\n__c__"));
  CHECK(edit("**a** b\nc **d**", " b\nc ", "**a b**\n**c d**", " b**\n**c "));
  CHECK(edit("**a b**\n**c d**", "b**\n**c", "**a** b\nc **d**", "b\nc"));
  CHECK(edit("**a b**\nplain", "b**\nplain", "**a b**\n**plain**", "b**\n**plain"));
  CHECK(edit("## 海 ###\r\n> 12. [x] 湾", " ###\r\n> 12. [x] 湾",
             "## 海 ###\r\n> 12. [x] **湾**", " ###\r\n> 12. [x] **湾"));
  for (Text text : {" \n\t", "#   \n- [X] \r\n> ", "**ok**\n**# title**", "**ok**\n- **[x] task**",
                    "**ok**\n# **title ###**", "**a|b**\n**---|---**", "**ok**\n> **> quote**"})
    CHECK(refuse(text, text));
  CHECK(refuse("first\n[ok](url)", "first\n[ok](ur"));
  CHECK(refuse("first\n`code`", "first\n`co"));
  // A styled fragment in an enable-only pass is still subject to the
  // same protected endpoints as a fragment that needs to be changed.
  CHECK(refuse("first\n[**ok**](url)", "first\n[**ok**](ur"));
  CHECK(refuse("first\n**`code`**", "first\n**`co"));
  CHECK(refuse("[x](url)**ok**\nlast", "rl)**ok**\nlast"));
  CHECK(edit("first\n**`code`**", "first\n**`code`**", "**first**\n**`code`**", "first**\n**`code`**"));
  CHECK(refuse("first\n~~~\n\n~~~", "first\n~~~\n"));
  CHECK(refuse("- parent\n    - child|\n---|---", "- parent\n    - child|"));

  constexpr auto limit = 64 * 1024;
  std::string wide = "first\n" + std::string(limit - 4, 'a');
  auto wrapped = "**first**\n**" + std::string(limit - 4, 'a') + "**";
  CHECK(edit(wide, wide, wrapped, Text(wrapped).substr(2, wrapped.size() - 4)));
  wide += 'a';
  CHECK(refuse(wide, wide));
  wrapped.insert(wrapped.size() - 2, "a");
  CHECK(refuse(wrapped, wrapped));
  for (bool remove : {true, false})
    for (bool extra : {true, false}) CHECK(budget(remove, extra));
  return 0;
}
