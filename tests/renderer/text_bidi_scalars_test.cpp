#include "text/text_bidi_explicit_internal.hpp"
#include "text/text_measurement_internal.hpp"
#include "text/text_shaping_native_internal.hpp"
#include "text/text_visual_internal.hpp"

#include <iostream>
#include <string>
#include <string_view>

namespace {
using namespace cgpui;

// UAX #9 scalar tests run before the editor's grapheme projection. Exercise
// production level runs and the same L1/L2 traversal used to paint a line.
std::string inspect(std::string_view text, char mode) {
  std::vector<TextGraphemeColumn> columns;
  std::vector<detail::BidiClass> types;
  for (std::size_t i = 0, len; i < text.size(); i += len) {
    types.push_back(detail::bidi_class(text_shaping_decode_utf8(text, i, &len)));
    columns.push_back({columns.size(), columns.size() + 1, i, i + len});
  }
  const bool rtl = mode == '2' ? detail::resolve_isolate_directions(types) : mode == '1';
  TextShapeRun run;
  run.text = text;
  run.direction = rtl ? TextShapingDirection::right_to_left : TextShapingDirection::left_to_right;
  const auto runs = build_text_bidi_runs(run, columns);
  std::string result = rtl ? "1;" : "0;";
  std::size_t index = 0;
  for (const auto& span : runs) {
    if (span.column_start != index || span.column_end <= index || span.column_end > columns.size() ||
        span.embedding_level > 126) return "!runs";
    for (; index < span.column_end; ++index) {
      if (index) result += ' ';
      result += detail::bidi_removed(types[index]) ? "x" : std::to_string(span.embedding_level);
    }
  }
  if (index != columns.size()) return "!coverage";
  result += ';';
  detail::visit_visual_columns({run, columns, runs}, 0, columns.size(),
      [&](const TextGraphemeColumn& c, bool) {
        if (!detail::bidi_removed(types[c.column_start])) {
          if (result.back() != ';') result += ' ';
          result += std::to_string(c.column_start);
        }
        return true;
      });
  return result;
}

// Unicode 15.1 BidiCharacterTest.txt, including overrides and nested
// isolates. © 2023 Unicode, Inc. See docs/licenses/Unicode-3.0.txt.
bool examples() {
  struct Case { char mode; std::string_view text, result; };
  constexpr Case cases[]{
      {'2', "\u202ea\u202ab\u202c\u2066c\u2069\u202ad\u202ce\u202c",
       "0;x 1 x 2 x 1 2 1 x 2 x 1 x;11 9 7 6 5 3 1"},
      {'1', "א\u2067\u202aA", "1;1 1 x 4;3 1 0"},
      {'0', "א\u2066\u202a\u2069ב", "0;1 1 x 1 1;4 3 1 0"},
      {'2', "\u2068\u2067א\u2069b\u2069", "0;0 2 3 2 2 0;0 1 2 3 4 5"},
      {'0', "א1-\u03081", "0;1 2 1 1 2;4 3 2 1 0"},
      {'0', "א(1)\u0483a", "0;1 1 2 1 1 0;4 3 2 1 0 5"},
  };
  for (const auto& c : cases) {
    const auto got = inspect(c.text, c.mode);
    if (got != c.result) {
      std::cerr << "expected " << c.result << ", got " << got << '\n';
      return false;
    }
  }
  return true;
}
bool overflow() {
  // 63 RLEs reach level 125. Extra pushes must not pop a valid
  // embedding, including PDF inside an overflowing isolate.
  std::string text;
  for (int i = 0; i < 63; ++i) text += "\u202b";
  text += "\u202b\u2067\u202c\u2069\u202cA";
  for (int i = 0; i < 63; ++i) text += "\u202c";
  text += "B";
  const auto m = measure_text(text);
  bool deep = false;
  for (const auto& run : m.bidi_runs) {
    if (run.column_start <= 68 && 68 < run.column_end) deep = run.embedding_level == 126;
    if (run.embedding_level > 126) return false;
  }
  if (!deep || m.bidi_runs.empty() || m.bidi_runs.back().embedding_level != 0) return false;
  // Resolving a long prefix of unmatched FSI by rescanning each suffix
  // would do quadratic work even before the embedding limit is applied.
  text.clear();
  for (int i = 0; i < 16384; ++i) text += "\u2068";
  text += "א";
  const auto nested = measure_text(text);
  return nested.grapheme_columns.size() == 16385 && !nested.bidi_runs.empty() &&
         nested.bidi_runs.back().embedding_level == 125;
}
} // namespace

int main(int argc, char** argv) {
  if (argc == 1) {
    cgpui::set_default_text_shaping_backend(cgpui::TextShapingBackend::deterministic_fallback);
    return examples() && overflow() ? 0 : 1;
  }
  if (argc != 2 || std::string_view(argv[1]) != "--scalars") return 2;
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  std::string row;
  while (std::getline(std::cin, row)) {
    if (row.size() < 2 || row[0] < '0' || row[0] > '2') return 3;
    std::cout << inspect(std::string_view(row).substr(1), row[0]) << '\n';
  }
  return std::cin.eof() && std::cout.flush() ? 0 : 4;
}
