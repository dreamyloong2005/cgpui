#include "cgpui/markdown/document.hpp"

#include <initializer_list>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::markdown;

struct Part {
  BlockKind kind;
  std::string_view text;
};

// Check boundaries against the original byte strings, not another parse.
bool matches(const Document& doc, std::initializer_list<Part> parts) {
  if (doc.blocks().size() != parts.size()) return false;
  std::size_t offset = 0, index = 0;
  for (const auto& part : parts) {
    const auto& b = doc.blocks()[index++];
    if (!b.id || b.kind != part.kind || b.begin != offset || b.end != offset + part.text.size() ||
        doc.source().substr(offset, part.text.size()) != part.text) return false;
    offset = b.end;
  }
  return offset == doc.source().size();
}
} // namespace

int main() {
  using enum cgpui::markdown::BlockKind;
  Document doc;
  const std::string wide(1 << 20, 'x');
  const std::string prefix = "# one\r\n\r";
  const auto paragraph_text = wide + "\nsecond\r";
  const auto header = "left | " + wide + "\r\n";
  const auto body = "--- | ---\n" + wide + " | y\r";
  const auto code = "~~~\r\n" + wide + "\r~~~\n";
  const auto initial = prefix + paragraph_text + header + body + code;
  CHECK(doc.reset(initial));
  CHECK(matches(doc, {{heading, "# one\r\n"}, {blank, "\r"}, {paragraph, paragraph_text},
                      {table, header + body}, {fence, code}}));
  const auto last = doc.blocks().back().id;
  // Break the rule, merging both wide lines and the former body. The
  // following fence must be left for the next block, not consumed by lookahead.
  const auto at = prefix.size() + paragraph_text.size() + header.size();
  CHECK(doc.replace(at, at + 1, "x"));
  auto changed = paragraph_text + header + body;
  changed[at - prefix.size()] = 'x';
  CHECK(matches(doc, {{heading, "# one\r\n"}, {blank, "\r"}, {paragraph, changed}, {fence, code}}));
  CHECK(doc.blocks().back().id == last);
  CHECK(doc.replace(at, at + 1, "-") && doc.source() == initial);
  CHECK(matches(doc, {{heading, "# one\r\n"}, {blank, "\r"}, {paragraph, paragraph_text},
                      {table, header + body}, {fence, code}}));
  // Rejoin split CR/LF at the table boundary. A final unterminated
  // physical line and a trailing empty line both stop at source.size().
  const auto seam = prefix.size() + paragraph_text.size();
  CHECK(doc.replace(seam, seam, "\n"));
  CHECK(matches(doc, {{heading, "# one\r\n"}, {blank, "\r"}, {paragraph, paragraph_text + "\n"},
                      {table, header + body}, {fence, code}}));
  const auto begin = doc.blocks().back().begin;
  CHECK(doc.replace(begin, doc.source().size(), wide));
  CHECK(matches(doc, {{heading, "# one\r\n"}, {blank, "\r"}, {paragraph, paragraph_text + "\n"},
                      {table, header + body}, {paragraph, wide}}));

  // With a matching rule the table takes precedence over a nested item.
  // The rule ends at EOF without a newline or body row.
  const std::string nested = "- p\r\n    - k|v\r---|---";
  const auto rule = nested.find("---");
  CHECK(doc.reset(nested));
  CHECK(matches(doc, {{list, "- p\r\n"}, {table, "    - k|v\r---|---"}}));
  CHECK(doc.replace(rule, rule + 1, "x"));
  CHECK(matches(doc, {{list, "- p\r\n"}, {list, "    - k|v\r"}, {paragraph, "x--|---"}}));
  CHECK(doc.replace(rule, rule + 1, "-"));
  CHECK(matches(doc, {{list, "- p\r\n"}, {table, "    - k|v\r---|---"}}));
  return 0;
}
