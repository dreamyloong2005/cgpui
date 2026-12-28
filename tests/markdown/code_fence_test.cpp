#include "../../src/markdown/code_fence_internal.hpp"

#include <algorithm>
#include <iostream>
#include <random>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui::markdown;
  using namespace cgpui::markdown::detail;
  Document doc;
  CodeFence fence;
  CodeState state;
  std::string source = "intro\r\n\r\n  ~~~~ C++ note\n";
  std::vector<std::vector<CodeSpan>> expected;
  std::vector<std::size_t> order;
  for (int row = 0; row < 1280; ++row) {
    const auto line = row % 83 == 0 ? "/* return" : row % 83 == 54 ? "*/ return 0;" :
                      row % 2 ? "auto s = \"// 海\";" : "// */";
    source += line;
    source += row % 3 ? "\r" : "\n";
    order.push_back(expected.size());
    lex_code(line, CodeLanguage::cpp, state, &expected.emplace_back());
  }
  source += "  ~~~~~  \n";
  CHECK(doc.reset(source) && doc.blocks().size() == 3);
  const auto block = doc.blocks().back();
  CHECK(block.kind == BlockKind::fence && fence.tokens(doc, block, 2).empty());
  CHECK(fence.tokens(doc, block, 3 + order.size()).empty());
  std::mt19937 random(31415);
  for (int pass = 0; pass < 3; ++pass) {
    if (pass == 1) std::ranges::reverse(order);
    if (pass == 2) std::ranges::shuffle(order, random);
    for (auto i : order) CHECK(fence.tokens(doc, block, 3 + i) == expected[i]);
  }

  // A retained fence can start at a different physical line after edits.
  CHECK(doc.replace(0, 0, "# 新\n\n") && doc.blocks().back().id == block.id);
  for (auto i : order) CHECK(fence.tokens(doc, doc.blocks().back(), 5 + i) == expected[i]);

  // Large lines skip style allocation, but not state transitions.
  CHECK(doc.reset("```cpp\n" + std::string(17000, ' ') + "/*\nauto\n```"));
  CHECK(fence.tokens(doc, doc.blocks().front(), 1).empty());
  CHECK(fence.tokens(doc, doc.blocks().front(), 2) ==
        std::vector<CodeSpan>{{0, 4, CodeToken::comment}});
  CHECK(fence.tokens(doc, doc.blocks().front(), 3).empty());
  CHECK(doc.reset("````cpp\n/*\n```"));
  CHECK(fence.tokens(doc, doc.blocks().front(), 2) ==
        std::vector<CodeSpan>{{0, 3, CodeToken::comment}});
  return 0;
}
