#include "cgpui/markdown/document.hpp"

#include <algorithm>
#include <iostream>
#include <iterator>
#include <random>
#include <unordered_set>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::markdown;

bool matches(const Document& doc, std::string_view expected) {
  Document fresh;
  if (doc.source() != expected || !fresh.reset(expected) ||
      fresh.blocks().size() != doc.blocks().size()) return false;
  std::unordered_set<std::uint64_t> ids;
  std::size_t end = 0;
  for (std::size_t i = 0; i < doc.blocks().size(); ++i) {
    const auto b = doc.blocks()[i], ref = fresh.blocks()[i];
    if (!b.id || !ids.insert(b.id).second || b.begin != end || b.end <= b.begin ||
        b.kind != ref.kind || b.begin != ref.begin || b.end != ref.end) return false;
    end = b.end;
  }
  return end == expected.size();
}
} // namespace

int main() {
  Document doc;
  std::string source;
  for (int i = 0; i < 5000; ++i) source += "段落 " + std::to_string(i) + "\n\n";
  CHECK(doc.reset(source) && doc.parsed_blocks() == 10'000);
  const auto initial = std::vector<Block>(doc.blocks().begin(), doc.blocks().end());
  const auto middle = initial[5000].begin;
  CHECK(doc.replace(middle, middle + 3, "新段"));
  source.replace(middle, 3, "新段");
  CHECK(doc.parsed_blocks() <= 3 && matches(doc, source));
  for (std::size_t i = 0; i < initial.size(); ++i) {
    CHECK((initial[i].id == doc.blocks()[i].id) == (i != 5000));
    CHECK(doc.blocks()[i].begin == initial[i].begin + (i > 5000 ? 3 : 0));
  }

  // Both markers in one edit: the previous paragraph and the fenced span
  // suffice. A rescanned closing marker is never an independent opening block.
  const auto first = doc.blocks()[1000].begin;
  const auto last = doc.blocks()[2500].begin;
  const auto code = "```md\n" + source.substr(first, last - first) + "```\n";
  CHECK(doc.replace(first, last, code));
  source.replace(first, last - first, code);
  CHECK(doc.parsed_blocks() <= 3 && matches(doc, source));
  CHECK(doc.blocks()[1000].kind == BlockKind::fence && doc.blocks()[1001].id == initial[2500].id);
  const auto before = doc.blocks()[999].id, after = doc.blocks()[1001].id;
  CHECK(doc.replace(first + 6, first + 6, "## Inside\n"));
  source.insert(first + 6, "## Inside\n");
  CHECK(doc.parsed_blocks() <= 3 && matches(doc, source));
  CHECK(doc.blocks()[999].id == before && doc.blocks()[1001].id == after);

  // A closing fence that becomes too short changes state until EOF.
  const auto closing = doc.blocks()[1000].end - 4;
  CHECK(doc.replace(closing, closing + 1, ""));
  source.erase(closing, 1);
  CHECK(matches(doc, source) && doc.blocks().size() == 1001);
  CHECK(doc.replace(closing, closing, "`"));
  source.insert(closing, "`");
  CHECK(matches(doc, source) && doc.parsed_blocks() > 7000);

  // Repeated identical lines must keep their distinct IDs after a splice.
  source = "# same\n# same\n# same\n";
  CHECK(doc.reset(source));
  const auto second = doc.blocks()[1].id, third = doc.blocks()[2].id;
  CHECK(doc.replace(7, 7, "# same\n"));
  CHECK(doc.blocks().size() == 4 && doc.blocks()[2].id == second && doc.blocks()[3].id == third);
  CHECK(doc.replace(7, 14, "") && doc.blocks()[1].id == second && doc.blocks()[2].id == third);

  // Deterministic splice fuzzing against a fresh document after every edit.
  std::mt19937 random(0xC5);
  constexpr std::string_view inserts[]{
      "", "\n", "\n\n", "\r", "\r\n", "# ", "> quote\n", "  - ", "2) ", " ", "abc",
      "    - child\n", "      1) deep\n", "汉", "🧑‍💻", "مرحبا", "`", "```cpp\n", "```\n", "~~~\n", "~~~~ ", "\t",
      "|a|b|\n", "---|---\n", "| :--- | ---: |\n", "|", "\\|", "\n# x\n\n"};
  source = "abc\r\n|a|b|\n---|---\n|3|4|\n\n~~~\rxy\n~~~\n";
  CHECK(doc.reset(source));
  for (int step = 0; step < 4000; ++step) {
    const auto boundary = [&](std::size_t index) {
      while (index < source.size() && (source[index] & 0xc0) == 0x80) ++index;
      return index;
    };
    const auto begin = boundary(random() % (source.size() + 1));
    const auto end = boundary(std::min(source.size(), begin + random() % 9));
    const auto text = inserts[random() % std::size(inserts)];
    CHECK(doc.replace(begin, end, text));
    source.replace(begin, end - begin, text);
    if (!matches(doc, source)) {
      std::cerr << "Incremental mismatch at step " << step << " (" << begin << ", " << end << ")\n";
      return 1;
    }
  }
  return 0;
}
