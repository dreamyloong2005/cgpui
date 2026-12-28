#include "cgpui/renderer/text/text_visual.hpp"

#include <iostream>
#include <span>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using enum TextCaretAffinity;
constexpr Rect box{{11, 7}, {500, 50}};

// Two ways to enter a shared stop. The rightward walk arrives from the
// previous visual column; the leftward walk arrives from the next.
struct Stop {
  std::size_t byte;
  float x;
  TextCaretAffinity right, left = right;
};

bool walk(const TextMeasurement& m, std::span<const Stop> expected) {
  const auto end = m.grapheme_columns.size();
  for (bool right : {false, true}) {
    auto at = text_visual_line_edge(m, 0, end, !right);
    for (std::size_t i = 0; i < expected.size(); ++i) {
      const auto& stop = expected[right ? i : expected.size() - 1 - i];
      CHECK(at && at->byte_offset == stop.byte);
      CHECK(at->affinity == (right ? stop.right : stop.left));
      CHECK(text_visual_caret_x(m, 0, end, at->byte_offset, at->affinity) == stop.x);
      at = text_visual_step(m, 0, end, *at, right);
    }
    CHECK(!at);
  }
  return true;
}

bool mixed() {
  // Visual columns: a b Bet Alef c d. At either bidi junction the two
  // touching glyph edges have the same x but *different* source offsets.
  const auto m = measure_text("abאבcd", {}, 20);
  constexpr Stop stops[]{
      {0, 0, downstream}, {1, 10, upstream, downstream}, {2, 20, upstream}, {6, 20, upstream},
      {4, 30, downstream, upstream}, {2, 40, downstream}, {6, 40, downstream},
      {7, 50, upstream, downstream}, {8, 60, upstream}};
  CHECK(walk(m, stops));
  CHECK(text_visual_caret_x(m, 0, 6, 2) == 40 && text_visual_caret_x(m, 0, 6, 6) == 40);
  struct Hit { float x; std::size_t column; TextVisualCaret caret; };
  constexpr Hit hits[]{{18, 1, {2, upstream}}, {22, 4, {6, upstream}},
                       {38, 2, {2, downstream}}, {42, 6, {6, downstream}}};
  for (const auto& test : hits) {
    std::optional<std::size_t> column;
    const auto hit = hit_test_text_position(m, box, {box.origin.x + test.x, 8}, column);
    CHECK(column == test.column && TextVisualCaret{hit.byte_offset, hit.affinity} == test.caret);
  }
  CHECK(!text_visual_step(m, 0, 6, {3, downstream}, true)); // Inside Alef.
  CHECK(!text_visual_step(m, 2, 4, {1, downstream}, false));
  CHECK(!text_visual_step(m, 0, 6, {0, static_cast<TextCaretAffinity>(2)}, true));
  CHECK(!text_visual_step(m, 0, 7, {}, true) && !text_visual_line_edge(m, 4, 2, true));
  CHECK(!text_visual_line_edge(m, 0, 7, false) && !text_visual_line_edge({}, 0, 0, true));
  return true;
}

bool rtl() {
  const auto m = measure_text("אבג", {}, 20);
  constexpr Stop pure[]{{6, 0, upstream}, {4, 10, downstream, upstream},
                        {2, 20, downstream, upstream}, {0, 30, downstream}};
  CHECK(walk(m, pure));
  CHECK(text_visual_step(m, 0, 3, {6, downstream}, true) == TextVisualCaret{4, downstream});
  CHECK(text_visual_step(m, 0, 3, {0, upstream}, false) == TextVisualCaret{2, upstream});
  CHECK(text_visual_caret_x(m, 0, 3, 0, upstream) == 30);
  CHECK(text_visual_caret_x(m, 0, 3, 6, downstream) == 0);
  // Dalet Gimel 1 2 Bet Alef. The digits stay in ascending order.
  constexpr Stop digits[]{
      {0, 0, downstream}, {1, 10, upstream}, {11, 10, upstream},
      {9, 20, downstream, upstream}, {7, 30, downstream}, {5, 30, downstream},
      {6, 40, upstream, downstream}, {7, 50, upstream}, {5, 50, upstream},
      {3, 60, downstream, upstream}, {1, 70, downstream}, {11, 70, downstream}, {12, 80, upstream}};
  return walk(measure_text("aאב12גדb", {}, 20), digits);
}

bool wrap() {
  const auto m = measure_text("abcd", {}, 20);
  const auto layout = wrap_text_measurement(m, 20);
  CHECK(layout.lines.size() == 2 && layout.lines.front().break_kind == TextWrapBreakKind::soft);
  const Rect bounds{{}, {20, 80}};
  const auto a = hit_test_text_position(m, bounds, {19, 1});
  const auto b = hit_test_text_position(m, bounds, {1, layout.lines.back().origin.y + 1});
  CHECK(a.byte_offset == 2 && a.affinity == upstream);
  CHECK(b.byte_offset == 2 && b.affinity == downstream);
  CHECK(text_visual_line_edge(m, 0, 2, true) == TextVisualCaret{2, upstream});
  CHECK(text_visual_line_edge(m, 2, 4, false) == TextVisualCaret{2, downstream});
  CHECK(text_visual_caret_x(m, 0, 2, 2, downstream) == 20 && text_visual_caret_x(m, 2, 4, 2, upstream) == 0);
  CHECK(!text_visual_step(m, 0, 2, {2, downstream}, true));
  CHECK(!text_visual_step(m, 2, 4, {2, upstream}, false));
  const auto hard = measure_text("a\r\n\r\nb", {}, 20);
  const auto lines = wrap_text_measurement(hard, 20).lines;
  CHECK(lines.size() == 3 && lines[1].column_start == lines[1].column_end);
  CHECK(!text_visual_line_edge(hard, lines[1].column_start, lines[1].column_end, true));
  CHECK(!text_visual_step(hard, 0, 1, {1, upstream}, true));
  return true;
}

bool zero_width() {
  const auto m = measure_text("A\u200e\u200e\u200e\u200eB", {}, 20);
  constexpr Stop controls[]{
      {0, 0, downstream}, {1, 10, upstream, downstream}, {4, 10, upstream, downstream},
      {7, 10, upstream, downstream}, {10, 10, upstream, downstream},
      {13, 10, upstream, downstream}, {14, 20, upstream}};
  CHECK(walk(m, controls));
  // A synthetic missing-ink run: both affinities at byte 1 have the same
  // position but are separated in pen order by two other logical stops.
  auto flat = measure_text("AאבB", {}, 20);
  flat.grapheme_columns.at(1).advance = flat.grapheme_columns.at(2).advance = 0;
  constexpr Stop coincident[]{{0, 0, downstream}, {1, 10, upstream, downstream},
                              {5, 10, upstream, downstream}, {3, 10, downstream, upstream}, {6, 20, upstream}};
  return walk(flat, coincident);
}
} // namespace

int main() {
  set_default_text_shaping_backend(TextShapingBackend::deterministic_fallback);
  return mixed() && rtl() && wrap() && zero_width() ? 0 : 1;
}
