#include "cgpui/markdown/document.hpp"

#include <algorithm>
#include <iostream>
#include <iterator>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui::markdown;
  using enum BlockKind;
  Document doc;
  CHECK(doc.source().empty() && doc.blocks().empty() && !doc.parsed_blocks());
  struct Part { BlockKind kind; std::string_view text; };
  const Part parts[]{
      {heading, "# 你好 👋\r\n"},
      {paragraph, "First line\n第二行\r"},
      {blank, "  \t\r\n"},
      {list, "  - item\n"},
      {list, "1. one\n"},
      {list, "22) two\n"},
      {quote, "> quoted\n"},
      {quote, ">> nested\n"},
      {paragraph, "ordinary\n"},
      {table, "Name | Unit\n:--- | ---:\nCPU | %\n"},
      {paragraph, "after table\n"},
      {table, "| A \\| B | C |\n| :---: | --- |\n| foo | bar |\n"},
      {heading, "### End\n"},
      {blank, "\n"},
      {paragraph, "#not heading\n####### not heading\n1.2\n-foo\n"},
      {fence, "  ````cpp\r\n```\n~~~\n# inside\n```` nope\n   ````` \t\r\n"},
      {fence, "~~~language\n```\n> literal\n~~~~\n"},
      {paragraph, "```foo`bar\n    ~~~\n"},
      {fence, "```\nnot closed\n# still code"},
  };
  std::string original;
  for (const auto& part : parts) original += part.text;
  CHECK(doc.reset(original) && doc.source() == original);
  CHECK(doc.blocks().size() == std::size(parts) && doc.parsed_blocks() == std::size(parts));
  std::size_t offset = 0;
  for (std::size_t i = 0; i < std::size(parts); ++i) {
    const auto b = doc.blocks()[i];
    CHECK(b.id && b.kind == parts[i].kind && b.begin == offset);
    CHECK(doc.source().substr(b.begin, b.end - b.begin) == parts[i].text);
    offset = b.end;
  }
  CHECK(offset == original.size());

  const auto saved = std::vector<Block>(doc.blocks().begin(), doc.blocks().end());
  for (const auto* invalid : {"\x80", "\xc0\xaf", "\xe0\x80\xaf", "\xed\xa0\x80",
                              "\xf0\x80\x80\x80", "\xf4\x90\x80\x80", "\xe4\xb8", "\xc2x"}) {
    CHECK(!doc.reset(invalid) && !doc.replace(0, 0, invalid));
  }
  CHECK(!doc.replace(3, 3, "x") && !doc.replace(2, 4, "x"));
  const auto emoji = original.find("👋");
  CHECK(!doc.replace(emoji + 1, emoji + 4, ""));
  CHECK(!doc.replace(1, 0, "") && !doc.replace(0, std::numeric_limits<std::size_t>::max(), ""));
  CHECK(doc.source() == original && doc.parsed_blocks() == saved.size());
  CHECK(std::ranges::equal(doc.blocks(), saved));
  CHECK(doc.replace(0, original.size(), original) && !doc.parsed_blocks());
  CHECK(doc.replace(emoji, emoji + 4, "世界") && doc.blocks()[0].id != saved[0].id);
  CHECK(doc.blocks()[1].id == saved[1].id && doc.blocks()[1].begin == saved[1].begin + 2);

  CHECK(doc.reset("A | B\n-- | ---\nplain\n"));
  CHECK(doc.blocks().size() == 1 && doc.blocks().front().kind == paragraph);
  CHECK(doc.replace(6, 6, "-") && doc.blocks().size() == 2 && doc.blocks()[0].kind == table);
  CHECK(doc.replace(6, 7, "") && doc.blocks().size() == 1 && doc.blocks()[0].kind == paragraph);
  CHECK(doc.reset("A | B\n--- | --- | ---\n") && doc.blocks()[0].kind == paragraph);
  CHECK(doc.reset("A\n#") && doc.blocks().size() == 2);
  CHECK(doc.replace(3, 3, "x") && doc.blocks().size() == 1);
  CHECK(doc.replace(0, 1, doc.source().substr(2)) && doc.source() == "#x\n#x");
  const auto previous = doc.blocks().front().id;
  CHECK(doc.reset(doc.source()) && doc.blocks().front().id != previous);
  CHECK(doc.replace(0, doc.source().size(), "") && doc.blocks().empty());
  CHECK(doc.reset(std::string_view("a\0b", 3)) && doc.source().size() == 3);
  CHECK(doc.reset({}) && doc.blocks().empty());
  return 0;
}
