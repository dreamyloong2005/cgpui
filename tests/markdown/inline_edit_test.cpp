#include "cgpui/markdown/editor.hpp"

#include <algorithm>
#include <iostream>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::markdown;
using View = std::string_view;

bool edit(View before, View selection, View marker, View after, View result) {
  const auto start = before.find(selection), end = start + selection.size();
  const auto left = after.find(result), right = left + result.size();
  if (start == View::npos || left == View::npos) return false;
  for (bool reverse : {false, true}) {
    Editor e;
    const auto& doc = e.document();
    if (!e.reset(before) || !e.select(reverse ? end : start, reverse ? start : end)) return false;
    const auto revision = e.revision();
    const auto edited = [&] {
      return doc.source() == after && e.anchor() == (reverse ? right : left) && e.head() == (reverse ? left : right);
    };
    if (!e.toggle_marker(marker) || !edited() || e.revision() != revision + 1 || !e.undo() || e.can_undo() ||
        doc.source() != before || e.anchor() != (reverse ? end : start) || e.head() != (reverse ? start : end) ||
        !e.redo() || !edited() || e.can_redo()) {
      std::cerr << before << " / " << selection << " -> " << doc.source() << ' ' << e.anchor() << ':' << e.head() << '\n';
      return false;
    }
  }
  return true;
}

bool rejects(View source, View selected, View marker) {
  Editor e;
  const auto a = source.find(selected), b = a + selected.size();
  if (a == View::npos || !e.reset(source) || !e.select(b, a) || !e.replace("temp") || !e.undo()) return false;
  const auto rev = e.revision(), bytes = e.history_bytes();
  return !e.toggle_marker(marker) && e.revision() == rev && e.history_bytes() == bytes && !e.can_undo() &&
         e.head() == a && e.anchor() == b && e.document().source() == source && e.redo();
}
} // namespace

int main() {
  CHECK(edit("**潮汐**", "潮汐", "*", "***潮汐***", "潮汐"));
  CHECK(edit("**潮汐**", "**潮汐**", "*", "***潮汐***", "潮汐"));
  CHECK(edit("***潮汐***", "***潮汐***", "**", "*潮汐*", "潮汐"));
  CHECK(edit("**__潮汐__**", "**__潮汐__**", "**", "潮汐", "潮汐"));
  CHECK(rejects("**__潮汐__**", "潮", "**"));
  CHECK(edit("___abc___", "abc", "*", "__abc__", "abc"));
  CHECK(edit("**a b**", "a", "*", "***a* b**", "a"));
  CHECK(edit("**a b**", "b", "*", "**a *b***", "b"));
  CHECK(edit("**a *b***", "b", "*", "**a b**", "b"));
  CHECK(edit("***a** b*", "a", "**", "*a b*", "a"));
  CHECK(edit("**a b**", "b", "**", "**a** b", "b"));
  CHECK(edit("**a** b", "b", "**", "**a b**", "b"));
  CHECK(edit("**abc**", "b", "**", "**a**b**c**", "b"));
  CHECK(edit("**a**b**c**", "b", "**", "**abc**", "b"));
  CHECK(edit("**a 海 c**", "海", "**", "**a** 海 **c**", "海"));
  CHECK(edit("**a** 海 **c**", "海", "**", "**a 海 c**", "海"));
  CHECK(edit("~~**星**~~", "星", "~~", "**星**", "星"));
  CHECK(edit("**~~星~~**", "星", "**", "~~星~~", "星"));
  CHECK(edit("a **海** *湾*", "a **海** *湾*", "**", "**a 海 *湾***", "a 海 *湾*"));
  CHECK(edit("**a** b", "a** b", "**", "**a b**", "a b"));
  CHECK(edit("a **b**", "a **b", "**", "**a b**", "a b"));
  CHECK(edit("**a** b **c**", "a** b **c", "**", "**a b c**", "a b c"));
  CHECK(edit("**[x](u)**", "x", "**", "[x](u)", "x"));
  CHECK(edit("**a [x](u) b**", "x", "**", "**a** [x](u) **b**", "x"));
  CHECK(edit("~~![*海*](a(b))~~", "海", "~~", "![*海*](a(b))", "海"));
  CHECK(edit("# [**👩🏾‍💻**](a(*b*)) ###", "👩🏾‍💻", "*", "# [***👩🏾‍💻***](a(*b*)) ###", "👩🏾‍💻"));
  CHECK(edit("> - [x] *אבג*\r\n", "אבג", "**", "> - [x] ***אבג***\r\n", "אבג"));
  CHECK(edit("a|b\n---|---\n**e\u0301**|z", "e\u0301", "*", "a|b\n---|---\n***e\u0301***|z", "e\u0301"));
  CHECK(edit("![**海**](a.png)", "海", "~~", "![**~~海~~**](a.png)", "海"));
  CHECK(rejects("[a](dir/file)", "dir", "*"));
  CHECK(rejects("`**raw**`", "raw", "**"));
  CHECK(rejects("```cpp\nraw\n```", "raw", "~~"));
  CHECK(rejects("a|b\n---|---\nx|y", "x|y", "**"));
  CHECK(rejects("**# title**", "# title", "**"));
  CHECK(rejects("**- item**", "- item", "**"));
  CHECK(rejects("- **[x] item**", "[x] item", "**"));
  CHECK(rejects("# **a ###**", "a ###", "**"));
  CHECK(rejects("a|b\n**---**|---", "---", "**"));
  CHECK(rejects("x|y\n**---**|---\n---|---\nA|B", "---", "**")); // table header, not a rule
  CHECK(rejects("x **🇦**🇧", "🇦", "**"));
  CHECK(rejects("abc", "bc", "_")); // single underscore follows inline word rules
  Editor e;
  CHECK(e.reset("x|y\n---|---\n**---**|---") && e.select(14, 17) && e.toggle_marker("**"));
  CHECK(e.document().line(2) == "---|---" && e.document().blocks().size() == 1 && e.undo());
  CHECK(e.reset("a|b\n---|---\nx|y") && e.find("x") && e.extend_table_range(0, 1));
  const auto range = e.table_range();
  CHECK(range && !e.toggle_marker("`") && e.table_range() == range && !e.can_undo());
  CHECK(e.toggle_marker("**") && e.table_range() == range && e.copy_table_range() == "**x**\t**y**");
  CHECK(e.undo() && e.table_range() == range && e.copy_table_range() == "x\ty");
  std::string text;
  for (int i = 0; i < 10'000; ++i) text += "# **sail**\n";
  CHECK(e.reset(text));
  const auto tail = e.document().blocks().back().id, offset = e.document().line_start(5000) + 4;
  CHECK(e.select(offset, offset + 4) && e.toggle_marker("*"));
  CHECK(e.document().line(5000) == "# ***sail***" && e.document().parsed_blocks() <= 3);
  CHECK(e.history_bytes() == 10 && e.document().blocks().back().id == tail && e.undo() && e.document().source() == text);
  return 0;
}
