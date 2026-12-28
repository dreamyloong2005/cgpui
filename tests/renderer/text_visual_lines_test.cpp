#include "cgpui/renderer/text/text_visual_lines.hpp"

#include <iostream>
#include <optional>
#include <span>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using enum TextCaretAffinity;
using Lines = std::span<const TextWrapLine>;

// Independent physical order at 10 logical pixels per visible character.
// Only prescribe affinity where it distinguishes two different positions.
struct Stop {
  std::size_t byte, line;
  float x;
  std::optional<TextCaretAffinity> affinity = {};
};

bool walk(const TextMeasurement& m, Lines lines, std::span<const Stop> expected) {
  for (bool right : {false, true}) {
    const auto& start = right ? expected.front() : expected.back();
    std::optional<TextVisualCaret> at = TextVisualCaret{start.byte, start.affinity.value_or(downstream)};
    for (std::size_t i = 0; i < expected.size(); ++i) {
      const auto& want = expected[right ? i : expected.size() - 1 - i];
      CHECK(at && at->byte_offset == want.byte && (!want.affinity || at->affinity == *want.affinity));
      const auto location = text_visual_location(m, lines, *at);
      CHECK(location && location->line == want.line && want.line < lines.size());
      const auto& line = lines[want.line];
      const auto& box = location->caret;
      CHECK(box.origin.x == line.origin.x + want.x && box.origin.y == line.origin.y);
      CHECK(box.size.width == 1 && box.size.height == line.metrics.line_height);
      at = text_visual_step(m, lines, *at, right);
    }
    CHECK(!at);
  }
  return true;
}

bool soft() {
  const auto m = measure_text("abcde", {}, 20);
  auto lines = wrap_text_measurement(m, 20).lines;
  CHECK(lines.size() == 3 && lines[0].break_kind == TextWrapBreakKind::soft);
  // Independent placement and per-line metrics, not line index times pitch.
  lines[0].origin = {12, 3};
  lines[1].origin = {-5, 34};
  lines[1].metrics.line_height = 26;
  lines[2].origin = {9, 75};
  constexpr Stop stops[]{{0, 0, 0}, {1, 0, 10}, {2, 0, 20, upstream},
                         {2, 1, 0, downstream}, {3, 1, 10}, {4, 1, 20, upstream},
                         {4, 2, 0, downstream}, {5, 2, 10}};
  CHECK(walk(m, lines, stops));
  // In two RTL lines, the shared byte is at opposite OUTER edges.
  // The move between lines is from byte 0 to byte 8, not from 4 to 4.
  const auto rtl = measure_text("אבגד", {}, 20);
  const auto wrapped = wrap_text_measurement(rtl, 20);
  constexpr Stop reversed[]{{4, 0, 0, upstream}, {2, 0, 10}, {0, 0, 20},
                            {8, 1, 0}, {6, 1, 10}, {4, 1, 20, downstream}};
  return walk(rtl, wrapped.lines, reversed);
}

bool hard() {
  // A Bet Alef B / Dalet Gimel / C. Entering the middle line from
  // either side must use its physical edge, not the neighbouring byte.
  const auto m = measure_text("AאבB\r\nגד\nC", {}, 20);
  const auto lines = wrap_text_measurement(m, 100).lines;
  CHECK(lines.size() == 3 && lines[0].break_kind == TextWrapBreakKind::hard);
  constexpr Stop stops[]{
      {0, 0, 0}, {1, 0, 10, upstream}, {5, 0, 10, upstream}, {3, 0, 20},
      {1, 0, 30, downstream}, {5, 0, 30, downstream}, {6, 0, 40},
      {12, 1, 0}, {10, 1, 10}, {8, 1, 20}, {13, 2, 0}, {14, 2, 10}};
  return walk(m, lines, stops);
}

bool empty_lines() {
  const auto m = measure_text("\r\nA\n\nB\r", {}, 20);
  const auto lines = wrap_text_measurement(m, 100).lines;
  CHECK(lines.size() == 5);
  constexpr Stop stops[]{{0, 0, 0}, {2, 1, 0}, {3, 1, 10}, {4, 2, 0},
                         {5, 3, 0}, {6, 3, 10}, {7, 4, 0}};
  CHECK(walk(m, lines, stops));
  const auto blank = measure_text("", {}, 20);
  const auto layout = wrap_text_measurement(blank, 100);
  constexpr Stop single[]{{0, 0, 0}};
  return walk(blank, layout.lines, single);
}

bool invalid() {
  const auto m = measure_text("e\u0301\r\nא", {}, 20);
  auto lines = wrap_text_measurement(m, 100).lines;
  CHECK(lines.size() == 2 && lines[0].byte_end == 3 && lines[1].byte_start == 5);
  const auto refused = [&](Lines view, TextVisualCaret from) {
    return !text_visual_location(m, view, from) && !text_visual_step(m, view, from, false) &&
           !text_visual_step(m, view, from, true);
  };
  CHECK(refused({}, {}));
  CHECK(refused(lines, {0, static_cast<TextCaretAffinity>(2)}));
  // Between base and mark, inside the mark, inside CRLF, inside Alef, beyond EOF.
  for (std::size_t byte : {1, 2, 4, 6, 8})
    for (auto affinity : {upstream, downstream}) CHECK(refused(lines, {byte, affinity}));
  lines[0].column_end = m.grapheme_columns.size() + 1;
  CHECK(refused(lines, {}));
  CHECK(!text_visual_step(m, lines, {7, upstream}, false)); // Cannot enter an invalid neighbour.
  lines[0].column_end = 1;
  ++lines[0].byte_end; // Otherwise valid columns with a mismatched source range.
  CHECK(refused(lines, {}));
  return true;
}

bool collapse() {
  const auto m = measure_text("LאבגR", {}, 20);
  // The complete RTL run can be selected with coincident endpoints.
  CHECK(text_visual_selection_edge(m, 0, 5, 1, 7, false) == TextVisualCaret{7, upstream});
  CHECK(text_visual_selection_edge(m, 0, 5, 1, 7, true) == TextVisualCaret{1, downstream});
  // L + Alef consists of two disjoint visual intervals.
  CHECK(text_visual_selection_edge(m, 0, 5, 0, 3, false) == TextVisualCaret{0, downstream});
  CHECK(text_visual_selection_edge(m, 0, 5, 0, 3, true) == TextVisualCaret{1, downstream});
  CHECK(!text_visual_selection_edge(m, 0, 5, 3, 3, false));
  CHECK(!text_visual_selection_edge(m, 0, 6, 0, 3, false));
  return true;
}
} // namespace

int main() {
  set_default_text_shaping_backend(TextShapingBackend::deterministic_fallback);
  return soft() && hard() && empty_lines() && invalid() && collapse() ? 0 : 1;
}
