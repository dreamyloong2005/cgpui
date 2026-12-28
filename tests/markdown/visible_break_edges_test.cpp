#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;

bool change(Text before, Text selection, Text after, Text cursor) {
  const auto a = before.find('|');
  if (a == Text::npos) return false;
  std::string source(before);
  source.erase(a, 1);
  const auto b = a + selection.size();
  CHECK(Text(source).substr(a, selection.size()) == selection);
  const auto at = after.rfind(cursor);
  CHECK(at != Text::npos);
  for (const bool backward : {false, true}) {
    Editor e;
    CHECK(e.reset(source) && e.select(backward ? b : a, backward ? a : b));
    const auto rev = e.revision();
    CHECK(e.break_visible() && e.document().source() == after && e.head() == at && e.anchor() == at);
    CHECK(e.revision() == rev + 1 && e.history_bytes() > 0);
    CHECK(e.undo() && e.document().source() == source && !e.can_undo());
    CHECK(e.anchor() == (backward ? b : a) && e.head() == (backward ? a : b));
    CHECK(e.redo() && e.document().source() == after && e.head() == at && e.anchor() == at);
  }
  return true;
}

bool reject(Text source, std::size_t a, std::size_t b) {
  Editor e;
  CHECK(e.reset(source) && e.select(a, b) && e.replace("old draft") && e.undo());
  const auto revision = e.revision(), bytes = e.history_bytes();
  CHECK(!e.break_visible() && e.document().source() == source);
  CHECK(e.revision() == revision && e.history_bytes() == bytes && e.can_redo() && !e.can_undo());
  CHECK(e.anchor() == a && e.head() == b && e.redo());
  return true;
}

bool edges() {
  // A visual selection can span the entire label without covering
  // both delimiters. It must not leave a marker on either empty line.
  CHECK(change("**|ab**", "ab", "\n", ""));
  CHECK(change("|**ab**", "**ab", "\n", ""));
  CHECK(change("[|ab](u)", "ab", "\n", ""));
  CHECK(change("- [x] **|ab**", "ab", "- [x] \n- [ ] ", ""));
  CHECK(change("a|**bc**", "", "a\n**bc**", "**bc"));
  CHECK(change("- a|bc**d**", "b", "- a\nc**d**", "c"));
  CHECK(change("# |~~~cpp\n# next", "", "\n# ~~~cpp\n# next", "# ~"));
  CHECK(change("# **|ab** ###", "", "\n# **ab** ###", "# **"));
  CHECK(change("# **|ab** ###", "a", "#  ###\n**b**", "b**"));
  CHECK(change("# **ab|** ###", "", "# **ab** ###\n", ""));
  CHECK(change("x\r**ab|**\nz", "", "x\r**ab**\n\nz", "\nz"));
  CHECK(reject("x\ny\r**ab**\nz", 6, 6));
  CHECK(reject("- top\n    -**ab**", 11, 11));
  CHECK(reject("**a**x~~~cpp", 5, 6));
  CHECK(reject("- aX    - **b**", 3, 4));
  CHECK(reject("- aX~~~cpp **b**", 4, 3));
  CHECK(change("**sea| level**", "", "**sea**\n **level**", " **"));
  CHECK(change("~~***sea \t|level***~~", "", "~~***sea***~~ \t\n~~***level***~~", "level"));
  CHECK(change("[**sea |level**](u)", "", "[**sea** ](u)\n[**level**](u)", "level"));
  CHECK(change("**[sea| level](u)**", "", "**[sea](u)**\n**[ level](u)**", " level"));
  CHECK(change("**a |b c**", "b", "**a** \n **c**", " **"));
  CHECK(change("### [**a|b**](m) ###  \rnext", "", "### [**a**](m) ###  \r[**b**](m)\rnext", "b**"));
  CHECK(change("### a|b ###  \nnext", "", "### a ###  \nb\nnext", "b"));
  CHECK(change("x**ab|cd**ef", "cd**ef", "x**ab**\n", ""));
  CHECK(change("|x**abcd**ef", "x**ab", "\n**cd**ef", "cd"));
  CHECK(change("a**b|\\*c**", "", "a**b**\n**\\*c**", "\\*"));
  CHECK(change("**a *b|c***", "", "**a *b***\n***c***", "c"));
  CHECK(change("a[**b|cd**](u) *m* [ef](v)g", "cd**](u) *m* [e", "a[**b**](u)\n[f](v)g", "f]"));
  CHECK(change("first\n    title\r> 099. [X] **a|b**", "",
               "first\n    title\r> 099. [X] **a**\r> 100. [ ] **b**", "b**"));
  CHECK(reject("![**ab**](x)", 5, 5));
  CHECK(reject("![abcd](x)", 5, 3));
  CHECK(reject("a[bc](path)d", 7, 9));
  CHECK(reject("x**e**\u0301y", 4, 4));
  CHECK(reject("a|b\n---|---\nx|**bc**", 17, 17));
  CHECK(reject("999999999. **xy**", 14, 14));
  CHECK(reject("**a**~~~cpp", 3, 3));
  CHECK(reject("**a**# header", 3, 3));
  CHECK(reject("lead\r**ab**\nnext", 5, 8)); // Removing a would coalesce CR and LF.
  CHECK(reject("**a**b|c\n---|---", 3, 3)); // Already a table.
  CHECK(reject("**a**b|c|d\n---|---", 3, 7)); // Would promote the new right half.
  CHECK(reject("**p|q**---|---\nx|y", 7, 7)); // A rule can also promote the left half.
  return true;
}
} // namespace

int main() { return edges() ? 0 : 1; }
