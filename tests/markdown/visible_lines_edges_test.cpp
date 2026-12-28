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

// Delimit the raw interval with two carets. No projection or inline parser
// is used to construct the expected text, caret or direction.
bool check(std::string source, Text expected = {}) {
  const auto a = source.find('^');
  CHECK(a != Text::npos);
  source.erase(a, 1);
  const auto b = source.find('^');
  CHECK(b != Text::npos && b > a);
  source.erase(b, 1);
  for (bool reverse : {false, true}) {
    const auto anchor = reverse ? b : a, head = reverse ? a : b;
    Editor e;
    const auto& doc = e.document();
    CHECK(e.reset(source) && e.select(anchor, head) && e.replace("draft") && e.undo());
    const auto bytes = e.history_bytes(), rev = e.revision();
    const std::vector<Block> before(doc.blocks().begin(), doc.blocks().end());
    if (expected.empty()) {
      CHECK(!e.break_visible() && doc.source() == source && e.revision() == rev);
      CHECK(std::ranges::equal(doc.blocks(), before) && e.anchor() == anchor && e.head() == head);
      CHECK(!e.can_undo() && e.can_redo() && e.history_bytes() == bytes && e.redo());
      continue;
    }
    const auto at = expected.find('^');
    CHECK(at != Text::npos);
    std::string after(expected);
    after.erase(at, 1);
    CHECK(e.break_visible() && doc.source() == after && e.anchor() == at && e.head() == at);
    CHECK(e.revision() == rev + 1 && e.can_undo() && !e.can_redo());
    CHECK(e.undo() && doc.source() == source && e.anchor() == anchor && e.head() == head);
    CHECK(e.redo() && doc.source() == after && e.head() == at && e.anchor() == at);
  }
  return true;
}

bool edges() {
  CHECK(check("**a ^b**\r\n> 009) [X] **c^ d**\nend")); // A space would be consumed by the task prefix.
  CHECK(check("[**a ^b**](one)\r\n**c^ d**\nend", "[**a** ](one)\r\n^ **d**\nend"));
  CHECK(check("**^ab**\n# title\n[xy^](u)", "\n^"));
  CHECK(check("**ab^**\nold\n[**^xy**](new)", "**ab**\n[**^xy**](new)"));
  CHECK(check("# **a^b** ###\r\n\n## [c^d](u) ##", "# **a** ###\r\n## [^d](u) ##"));
  CHECK(check("# **^ab** ###\n## [c^d](u)", "#  ###\n## [^d](u)"));
  CHECK(check("**a^b**\n## [cd^](u)", "**a**\n## ^"));
  // Padding or closing hashes would absorb the empty right title's caret.
  CHECK(check("**a^b**\n## [cd^](u) ##"));
  CHECK(check("**a^b**\n## [cd^](u)  "));
  CHECK(check("**a^b**\n##^"));
  CHECK(check("**a^b**\n-^"));
  CHECK(check("**a^b**\n> 3) [X]^"));
  CHECK(check("**a^b**\n>^", "**a**\n>^"));
  CHECK(check("999999999. **a^b**\n2) [x] *c^d*", "999999999. **a**\n2) [x] *^d*"));
  CHECK(check("- [X] **a^b**\n- parent\n    - **c^d**", "- [X] **a**\n    - **^d**"));
  CHECK(check("a**b^c**\n- parent\n    - **d^e**")); // Lost nested parent.
  CHECK(check("- **a^b**\ntext\nX^    - **b**")); // Newly exposed nested marker.
  CHECK(check("**a^b**\nold\n[cd](pa^th)"));
  CHECK(check("[ab](p^ath)\n**c^d**"));
  CHECK(check("**a^b**\n*^*cd**"));
  CHECK(check("**e^**\u0301\n**c^d**"));
  CHECK(check("**a^b**\n```txt\nbody\n```\n**c^d**"));
  // Both raw seams are already outside all wrappers: no reconstruction.
  CHECK(check("**a**^x\n~~~\ncode\n~~~\ny^**d**", "**a**\n^**d**"));
  CHECK(check("**a^b**\na|b\n---|---\n**c^d**"));
  CHECK(check("a|b\n---|---\nx|**a^b**\n# *c^d*"));
  CHECK(check("p\r**^ab**\n**c^d**"));
  CHECK(check("**a^b**\r**cd^**\nnext"));
  CHECK(check("**a^b**\nold\nX^~~~cpp\n# untouched"));
  CHECK(check("**a^b**\nold\nA|X^a|b\n---|---"));
  CHECK(check("**a|b^c**\nold\nX^---|---\nend"));
  CHECK(check("**a^b**\nplain\n**c^d**" + std::string(3840, 'z')));

  // Bound the entire replaced range including unselected wrappers.
  // The interior is one very long line, not an editable endpoint.
  constexpr auto limit = 16u * 1024u * 1024u;
  for (const auto extra : {0u, 1u}) {
    const auto raw = "**a^b**\r\n" + std::string(limit - 15 + extra, 'y') + "\n**c^d**";
    CHECK(check(raw, extra ? "" : "**a**\r\n**^d**"));
  }
  return true;
}
} // namespace

int main() { return edges() ? 0 : 1; }
