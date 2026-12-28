#include "text/text_measurement_internal.hpp"
#include "text/text_visual_internal.hpp"
#include "text/text_bidi_shaping_internal.hpp"

#include <iostream>
#include <string>
#include <string_view>
#include <utility>

namespace {
using namespace cgpui;

bool compact() {
  for (std::string_view text : {"א(ב)\r\nabc\nא(1)", "١(\u0332ב)\u0333", "𞤪(𞤺)𞤦", "א👩‍💻«ב»",
                                "א\u200d\u200d(1)", "א\t\t(\t   \t١)", "א(a١)١", "א([ב)]"}) {
    const auto columns = segment_text_graphemes(text);
    const auto ends = text_grapheme_ends(text);
    if (columns.size() != ends.size()) return false;
    for (auto direction : {TextShapingDirection::left_to_right, TextShapingDirection::right_to_left}) {
      const detail::BidiParagraph paragraph{text, direction};
      const auto levels = detail::bidi_levels(paragraph, {columns, {}});
      if (levels.size() != ends.size() || levels != detail::bidi_levels(paragraph, {{}, ends}))
        return false;
      const auto spans = detail::bidi_shape_spans(paragraph);
      std::size_t i = 0;
      for (auto span : spans) {
        const auto start = i;
        while (i < ends.size() && ends[i] <= span.byte_end) {
          if ((levels[i] % 2 != 0) != (span.direction == TextShapingDirection::right_to_left)) return false;
          ++i;
        }
        if (i == start || ends[i - 1] != span.byte_end) return false;
      }
      if (i != ends.size()) return false;
    }
  }
  return true;
}

// Report logical column levels, then the UTF-8 source offsets in visual order.
// Use the actual measurement and line visitor, not a test copy of L2.
std::string inspect(std::string_view text, bool rtl) {
  const auto direction = rtl ? TextShapingDirection::right_to_left : TextShapingDirection::left_to_right;
  auto shape = shape_text(text, FontDescriptor{}, 16, {}, {.direction = direction});
  auto columns = build_text_grapheme_columns(shape);
  const auto m = measure_shaped_text(std::move(shape), std::move(columns));
  const auto& cols = m.grapheme_columns;
  std::string result;
  for (const auto& run : m.bidi_runs) {
    if (run.column_start != result.size() || run.column_end <= run.column_start ||
        run.column_end > cols.size() || run.embedding_level > 2) return "!run";
    result.append(run.column_end - run.column_start, static_cast<char>('0' + run.embedding_level));
  }
  if (result.size() != cols.size() || m.base_direction != direction) return "!levels";
  detail::visit_visual_columns({m.shape_run, cols, m.bidi_runs}, 0, cols.size(),
      [&](const TextGraphemeColumn& column, bool) {
        result += ' ';
        result += std::to_string(column.byte_start);
        return true;
      });
  std::size_t offset = 0;
  for (const auto& c : cols) {
    if (c.byte_start != offset || c.byte_end <= offset) return "!column";
    offset = c.byte_end;
  }
  if (m.shape_run.text != text || m.shape_run.byte_length != text.size() || offset != text.size())
    return "!source";
  return result;
}

// BidiCharacterTest-15.1.0 lines 86, 209, 312, 316, 1248, 20114, 26314.
// Unicode data © 2023 Unicode, Inc. See docs/licenses/Unicode-3.0.txt.
bool examples() {
  struct Example { bool rtl; std::string_view text, expected; };
  constexpr Example cases[]{
      {false, "\u05d0(\u0332\u05d1)\u0333", "1111 7 5 2 0"},
      {false, "\u05d0(1)", "1121 4 3 2 0"},
      {true, "a \u2329b.1\u3009", "2222222 0 1 2 5 6 7 8"},
      {false, "\u05d0 \u2329\u05d1.1\u3009", "1111121 10 9 8 6 3 2 0"},
      {false, "\u05d0(\u05d1a)\u05d2", "101001 0 2 3 5 6 7"},
      {false, "\u05d0([\u05d1])", "111111 7 6 4 3 2 0"},
      {false, "\u05d0([\u05d1)]", "111110 6 4 3 2 0 7"},
  };
  for (const auto& test : cases) {
    const auto actual = inspect(test.text, test.rtl);
    if (actual != test.expected) {
      std::cerr << test.text << ": " << actual << " != " << test.expected << '\n';
      return false;
    }
  }
  for (auto count : {62, 63, 64}) {
    const auto text = "a" + std::string(count, '(') + "b" + std::string(count, ')');
    const auto levels = std::string(count + 2, '2') + std::string(count, count == 64 ? '1' : '2');
    if (!inspect(text, true).starts_with(levels + " ")) return false;
  }
  constexpr auto tabs = 16384;
  const auto row = "א(" + std::string(tabs, '\t') + "1)";
  if (!inspect(row, false).starts_with("11" + std::string(tabs, '0') + "21 ")) return false;
  return true;
}
} // namespace

int main(int argc, char** argv) {
  cgpui::set_default_text_shaping_backend(cgpui::TextShapingBackend::deterministic_fallback);
  if (argc == 1) return examples() && compact() ? 0 : 1;
  if (argc != 2 || std::string_view(argv[1]) != "--corpus") return 2;
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  std::string row;
  while (std::getline(std::cin, row)) {
    if (row.size() < 2 || (row[0] != '0' && row[0] != '1')) return 3;
    std::cout << inspect(std::string_view(row).substr(1), row[0] == '1') << '\n';
  }
  return std::cin.eof() && std::cout.flush() ? 0 : 4;
}
