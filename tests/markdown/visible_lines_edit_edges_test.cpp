#include "cgpui/markdown/editor.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;

bool check(std::string source, Text insert, Text result = {}) {
  const auto a = source.find('^');
  CHECK(a != Text::npos);
  source.erase(a, 1);
  const auto b = source.find('^');
  CHECK(b != Text::npos && b > a);
  source.erase(b, 1);
  for (const bool reverse : {false, true}) {
    Editor e;
    const auto& doc = e.document();
    const auto anchor = reverse ? b : a, head = reverse ? a : b;
    CHECK(e.reset(source) && e.select(anchor, head) && e.replace("draft") && e.undo());
    const auto rev = e.revision(), bytes = e.history_bytes();
    const std::vector<Block> blocks(doc.blocks().begin(), doc.blocks().end());
    const bool applied = insert.empty() ? e.erase_visible(reverse ? -1 : 1) : e.replace_visible(insert);
    if (result.empty()) {
      CHECK(!applied && doc.source() == source && e.revision() == rev);
      CHECK(std::ranges::equal(doc.blocks(), blocks) && e.anchor() == anchor && e.head() == head);
      CHECK(e.history_bytes() == bytes && !e.can_undo() && e.can_redo() && e.redo());
      continue;
    }
    std::string expected(result);
    const auto caret = expected.find('^');
    CHECK(caret != Text::npos);
    expected.erase(caret, 1);
    CHECK(applied && doc.source() == expected && e.anchor() == caret && e.head() == caret);
    CHECK(e.revision() == rev + 1 && e.can_undo() && !e.can_redo());
    CHECK(e.undo() && doc.source() == source && e.anchor() == anchor && e.head() == head);
    CHECK(e.redo() && doc.source() == expected && e.anchor() == caret && e.head() == caret);
  }
  return true;
}

bool edges() {
  CHECK(check("**a^bc**\nplain\n[x^y](west)", "X", "**a**X^[y](west)"));
  CHECK(check("- [x] **a^bc**\n- [ ] [d^e](east)", "", "- [x] **a**^[e](east)"));
  CHECK(check("[**a^bc**](left)\n> **d^e**", "港", "[**a**](left)港^**e**"));
  CHECK(check("# **a^b** ###\r\n## [c^d](u) ##", "X", "# **a**X^[d](u) ###"));
  CHECK(check("# **a^b** ###\n## [cd^](u) ##", "", "# **a**^ ###"));
  CHECK(check("**a^b**\n**c^d**", "", "**a^d**"));
  CHECK(check("***a^b***\n***c^d***", "", "***a^d***"));
  CHECK(check("~~**a^b**~~\n~~**c^d**~~", "", "~~**a^d**~~"));
  CHECK(check("x ``a^b``\n``c^d``", "", "x ``a^d``"));
  CHECK(check("- [X] __a^b__\n> __c^d__ [t](east)", "", "- [X] __a^d__ [t](east)"));
  CHECK(check("**a^b**\n*c^d*", ""));
  CHECK(check("**a^b**\n**c^d**", "港", "**a**港^**d**"));
  CHECK(check("# **^ab** ###\n**cd^**", ""));
  CHECK(check("# **^ab**\n**cd^**", "", "# ^"));
  CHECK(check("#^\n**c^d**", ""));
  CHECK(check("######^\n[c^d](u)", "X"));
  CHECK(check("# ^\n**c^d**", "", "# ^**d**"));
  CHECK(check("-^\n**cd^**", ""));
  CHECK(check("**^ab**\n**cd^**", "", "^"));
  CHECK(check("**ab^**\n[cd^](u)", "!", "**ab**!^"));
  CHECK(check("[**a ^bc**](left)\n> *d^ e*", "港", "[**a** ](left)港^ *e*"));
  CHECK(check("**a^b**\n[c^d](u)", "!")); // Would turn the surviving link into an image.
  CHECK(check("**a^b**\n[c^d](u)", "**X**"));
  CHECK(check("**a^b**\n[c^d](u)", "\r\n"));
  CHECK(check("**a^b**\n[c^d](u)", "\x80"));
  CHECK(check("**a^b**\n[c^d](u)", "\u0301")); // Joins a projected cluster across **.
  CHECK(check("**a^b**\n[cd](pa^th)", "X"));
  CHECK(check("**a^b**\n*^*cd**", "X"));
  CHECK(check("**e^**\u0301\n[c^d](u)", "X"));
  CHECK(check("p\r**^ab**\n**cd^**\nnext", ""));
  CHECK(check("**^ab**\n**cd^**", "~~~code"));
  CHECK(check("**^ab**\n**cd^**", "- [x] new"));
  CHECK(check("**a^b**\n[cd^](u)\n---|---", "|t"));
  CHECK(check("A|B\n**^ab**\n**cd^**", "---|---"));
  CHECK(check("A|B\n---|---\n# **a^b**\n**c^d**", "|t", "A|B\n---|---\n# **a**|t^**d**"));
  CHECK(check("- **a^b**\ntext\nX^tail\n    - nested", "X"));
  CHECK(check("**a^b**\n[c^d](u)", std::string(3840, 'x')));
  CHECK(check("**a**^x\n~~~\ncode\n~~~\ny^**d**", "X\nY", "**a**X\nY^**d**"));
  CHECK(check("**a^bc**\n~~~\ncode\n~~~\n[d^e](u)", "X"));
  CHECK(check("**a^bc**\na|b\n---|---\n[d^e](u)", "X"));
  CHECK(check("**a^bc**\n- [ ] [d^e](u)\n    - nested", "X"));
  for (const auto extra : {0u, 1u}) {
    const auto raw = "**a^b**\r\n" + std::string(16u * 1024u * 1024u - 15 + extra, 'y') + "\n**c^d**";
    CHECK(check(raw, "X", extra ? "" : "**a**X^**d**"));
  }
  return true;
}
} // namespace

int main() { return edges() ? 0 : 1; }
