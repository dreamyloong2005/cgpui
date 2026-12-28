#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui::markdown;
  using Text = std::string_view;
  Editor e;
  const auto& d = e.document();
  const auto at = [&](std::size_t pos) { return e.select(pos, pos); };
  const auto caret = [&](std::size_t pos) { return e.anchor() == pos && e.head() == pos; };

  // A caret arriving via F6 or a raw search can be in the middle of
  // a delimiter or a destination. Never type into an invisible token.
  constexpr Text link = "a**bc**[d](url)e";
  for (const auto pos : {2u, 6u, 10u, 12u}) {
    CHECK(e.reset(link) && at(pos) && e.replace("draft") && e.undo());
    const auto rev = e.revision();
    CHECK(!e.replace_visible("X") && !e.erase_visible(0) && !e.move_visible(2));
    CHECK(caret(pos) && d.source() == link && e.can_redo() && !e.can_undo() && e.revision() == rev);
  }
  CHECK(e.reset(link) && e.select(10, 14) && !e.erase_visible(1));
  CHECK(!e.replace_visible("secret") && d.source() == link && !e.can_undo());
  CHECK(at(12) && !e.replace_visible("X"));
  CHECK(e.erase_visible(-1) && d.source() == "a**bc**e" && e.undo() && caret(12));
  CHECK(at(4) && e.replace_visible("港") && d.source() == "a**b港c**[d](url)e");
  CHECK(e.undo() && at(link.size()) && e.replace_visible("!") && d.source() == "a**bc**[d](url)e!");

  // A joined grapheme may span several styles. A raw caret can split
  // the projected unit; it must not turn a partial selection into a cut.
  constexpr Text joined = "x**e**\u0301y";
  CHECK(e.reset(joined) && at(1) && e.move_visible(1) && caret(joined.find('y')));
  CHECK(e.erase_visible(-1) && d.source() == "xy" && e.undo());
  CHECK(e.select(1, 4) && !e.replace_visible("q") && !e.erase_visible(1) && d.source() == joined);
  // Arabic vowels and recitation marks are not separate deletion units.
  // The projection can join them to a letter across a closing marker.
  constexpr Text vowels = "**ب\u064e\u0651ت**";
  CHECK(e.reset(vowels) && !at(4) && !at(6) && e.move_visible(1) && caret(8));
  CHECK(e.erase_visible(-1) && d.source() == "**ت**" && e.undo() && caret(8));
  constexpr Text across = "[ب](u)\u064e\u0651ت";
  CHECK(e.reset(across) && e.move_visible(1) && caret(across.find("ت")));
  CHECK(e.erase_visible(-1) && d.source() == "ت" && e.undo());
  CHECK(e.select(0, 3) && !e.erase_visible(1) && d.source() == across && e.can_redo());
  constexpr Text flags = "🇨**🇳🇬**x";
  CHECK(e.reset(flags) && e.move_visible(1) && caret(flags.find("**x")));
  CHECK(e.move_visible(-1) && caret(0)); // no valid raw stop inside the second RI pair
  CHECK(e.reset("a*x* *y*b") && at(4) && !e.erase_visible(1)); // merging runs would change both styles
  CHECK(e.reset("a[x](u)y") && at(1) && !e.replace_visible("!") && d.source() == "a[x](u)y");
  CHECK(e.reset("a**b**c") && e.select(1, 4) && !e.replace_visible("**x**") && !e.can_undo());
  CHECK(e.reset("**a**\rb\nx") && e.select(3, 6) && !e.erase_visible(-1));
  CHECK(e.reset("left\r\n**海**") && at(4) && e.move_visible(1) && caret(6));
  CHECK(e.move_visible(1) && caret(11) && e.move_visible(-1) && caret(8));
  CHECK(e.move_visible(-1) && caret(4));
  CHECK(e.reset("left\r**x**\nright") && at(5) && !e.erase_visible(1));
  CHECK(e.reset("a**bc**d") && at(1) && e.move_visible(1, true));
  CHECK(e.break_visible() && d.source() == "a\n**c**d" && caret(4));
  CHECK(e.undo() && e.anchor() == 1 && e.head() == 4 && !e.can_undo());
  CHECK(at(4) && e.break_visible() && d.source() == "a**b**\n**c**d" && caret(9));
  CHECK(e.undo() && caret(4) && d.source() == "a**bc**d");
  CHECK(at(5) && e.break_visible() && d.source() == "a**bc**\nd" && e.undo() && caret(5));
  CHECK(e.reset("- [x] [**海**](t.md)\r\ntail") && at(6) && e.move_visible(1) && caret(12));
  CHECK(e.break_visible() && d.source() == "- [x] [**海**](t.md)\r\n- [ ] \r\ntail");
  CHECK(e.undo() && caret(12) && !e.can_undo());
  CHECK(at(3) && !e.break_visible() && e.can_redo()); // inside the task marker
  CHECK(e.select(3, d.line_start(1)) && !e.erase_visible(1) && !e.can_undo());
  CHECK(e.reset("# **a** ###") && e.move_visible(1) && caret(5));
  CHECK(e.replace_visible(" ") && d.source() == "# **a**  ###" && caret(8));
  CHECK(e.replace_visible("bay") && d.source() == "# **a** bay ###");
  CHECK(e.undo() && e.undo() && caret(5) && !e.can_undo());
  CHECK(e.reset("A | B\n---|---\nx | y") && at(d.line_start(2) + 1));
  CHECK(e.replace_visible(" ") && e.replace_visible("z") && d.line(2) == "x z | y");
  for (Text mark : {"*", "**", "~~"}) {
    CHECK(e.reset("L R") && at(2) && e.toggle_marker(mark));
    CHECK(e.replace_visible("岛") && d.source() == "L " + std::string(mark) + "岛" + std::string(mark) + "R");
    CHECK(e.undo() && e.undo() && d.source() == "L R");
  }

  // Neither a horizontal move nor a range operation may consume the
  // alignment row. A source selection on that row remains inspectable.
  constexpr Text table = "a|b\r\n---|---\nx|[y](u)\nend";
  const auto x = table.find('x'), y = table.find('y');
  CHECK(e.reset(table) && at(1) && e.move_visible(1) && caret(2));
  CHECK(e.move_visible(1) && caret(3) && e.move_visible(1) && caret(x));
  CHECK(e.move_visible(-1) && caret(3) && !e.erase_visible(1));
  CHECK(at(6) && !e.erase_visible(-1) && !e.replace_visible("!"));
  CHECK(e.move_visible(1) && caret(x) && e.select(3, x) && !e.erase_visible(-1));
  CHECK(e.select(5, 12) && !e.erase_visible(1) && !e.replace_visible("xx"));
  CHECK(at(y) && !e.replace_visible("|") && d.source() == table && !e.can_undo());
  CHECK(e.select_table_range(y) && !e.erase_visible(1) && !e.replace_visible("draft"));
  CHECK(e.table_range() && e.copy_table_range() == "[y](u)");
  CHECK(e.select(0, table.size()) && e.replace_visible("new") && d.source() == "new");

  // A literal source window follows source offsets, including when a
  // generated bullet or a stack of quote bars alone exceeds the budget.
  for (const auto& raw : {std::string("**a**") + std::string(3836, 'x'),
                          std::string("- ") + std::string(3838, 'a'),
                          std::string(1000, '>') + "**a**"}) {
    CHECK(e.reset(raw) && e.move_visible(1) && caret(1));
    CHECK(e.erase_visible(-1) && d.source() == Text(raw).substr(1));
  }
  CHECK(e.reset("- **a**" + std::string(3833, 'x')) && e.move_visible(1) && caret(5));
  CHECK(e.reset("```\r\n**a**\n```") && at(5) && e.move_visible(1) && caret(6));
  CHECK(e.erase_visible(-1) && d.line(1) == "*a**");
  return 0;
}
