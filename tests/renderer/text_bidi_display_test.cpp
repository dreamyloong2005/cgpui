#include "cgpui/renderer/text/text_bidi_window.hpp"
#include "cgpui/renderer/text/text_visual.hpp"

#include <iostream>
#include <string>
#include <string_view>

namespace {
using namespace cgpui;
using Text = std::string_view;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

std::string levels(const TextMeasurement& m) {
  std::string result;
  for (const auto& run : m.bidi_runs) {
    if (run.column_start != result.size() || run.column_end <= run.column_start ||
        run.column_end > m.grapheme_columns.size() || run.embedding_level > 9 ||
        (run.direction == TextShapingDirection::right_to_left) != (run.embedding_level % 2 == 1))
      return "!run";
    result.append(run.column_end - run.column_start, static_cast<char>('0' + run.embedding_level));
  }
  return result.size() == m.grapheme_columns.size() ? result : "!coverage";
}

bool examples() {
  struct Example { Text prefix, display, suffix, expected; };
  constexpr Example cases[]{
      // N0: the hidden opener and preceding strong letter resolve the closer.
      {"א(", "1)\u0483", "a", "211"}, {"א(a", "١)١ב", "", "2021"},
      {"א", "(1", ")a", "12"},
      // FSI sees the first strong letter in the suffix, not in a nested isolate.
      {"\u2068", "!?1", "א\u2069", "112"},
      {"\u2068", "\u2067א\u2069b", "\u2069", "2322"},
      // X9 retains source positions of removed codes at the preceding level.
      {"\u202e", "xy\u202cA", "", "1110"}, {"\u202d", "אב", "\u202c", "22"},
      // W1 precedes W4, even when the diacritic is part of the separator's column.
      {"א", "1-\u03081", "", "212"}, {"ب", "1-2", "", "212"},
      {"", "١٢", "", "22"}, {"", "abc", "א", "000"},
      {"A ", "אב  ", "12 ג", "1111"},
      // A prefix participates in scalar bidi resolution but the base
      // letter, if present, owns the projected grapheme level.
      {"x", "\u070fA", "y", "0"}, {"x", "\u070f\u070f\u200dA", "y", "0"},
      {"x", "\u070f", "", "1"}, {"x", "\u070f\u0860", "y", "1"},
  };
  for (const auto& c : cases) {
    const auto window = TextBidiWindow::resolve_display(c.prefix, c.display, c.suffix);
    CHECK(window);
    const auto m = window->measure();
    CHECK(m.shape_run.text == c.display && levels(m) == c.expected);
  }
  return true;
}

// Try every byte partition, including empty pieces and cuts inside UTF-8.
// Contiguous resolution is the oracle; the views need not share storage.
bool partitions(Text row) {
  for (std::size_t i = 0; i <= row.size(); ++i) {
    for (auto j = i; j <= row.size(); ++j) {
      const auto expected = TextBidiWindow::resolve(row, i, j);
      const std::string left(row.substr(0, i)), display(row.substr(i, j - i)), right(row.substr(j));
      const auto actual = TextBidiWindow::resolve_display(left, display, right);
      if (bool(expected) != bool(actual)) std::cerr << row << " cuts " << i << ", " << j << '\n';
      CHECK(bool(expected) == bool(actual));
      if (!actual) continue;
      const auto a = actual->measure({}, 20, {1.5F}), b = expected->measure({}, 20, {1.5F});
      const auto n = a.grapheme_columns.size();
      CHECK(a.shape_run.text == display && a.shape_run.byte_length == display.size());
      CHECK(n == b.grapheme_columns.size() && n && a.base_direction == b.base_direction);
      const auto got = levels(a);
      CHECK(!got.starts_with('!') && got == levels(b));
      for (std::size_t k = 0; k < n; ++k) {
        const auto& c = a.grapheme_columns[k];
        const auto& ref = b.grapheme_columns[k];
        CHECK(c.byte_start == ref.byte_start && c.byte_end == ref.byte_end);
        CHECK(text_visual_caret_x(a, 0, n, c.byte_start) == text_visual_caret_x(b, 0, n, c.byte_start));
      }
    }
  }
  return true;
}

bool boundaries() {
  CHECK(!TextBidiWindow::resolve_display("א", "", "ב"));
  CHECK(!TextBidiWindow::resolve_display("hello ", "123", " world"));
  CHECK(!TextBidiWindow::resolve_display("\xc0\x80", "א", ""));
  CHECK(!TextBidiWindow::resolve_display("א", "\xed\xa0\x80", ""));
  CHECK(!TextBidiWindow::resolve_display("", "א", "\xf0\x90"));
  CHECK(!TextBidiWindow::resolve_display("אa", "\u0301", "b"));
  CHECK(!TextBidiWindow::resolve_display("א", "a", "\u0301b"));
  CHECK(!TextBidiWindow::resolve_display("א👩\u200d", "💻", ""));
  CHECK(!TextBidiWindow::resolve_display("א", "👩", "\u200d💻"));
  CHECK(!TextBidiWindow::resolve_display("א🇦", "🇧", ""));
  CHECK(!TextBidiWindow::resolve_display("א", "🇦", "🇧"));
  CHECK(!TextBidiWindow::resolve_display("א\u070f", "\u0860", "b"));
  CHECK(!TextBidiWindow::resolve_display("א", "\u070f", "\u0860"));
  CHECK(TextBidiWindow::resolve_display("א", "\u070f\u0860\u0732", "b"));
  CHECK(TextBidiWindow::resolve_display("א🇦🇧", "🇨🇩", "🇪"));

  constexpr std::size_t limit = 65536;
  auto prefix = std::string(limit - 8, 'a') + "\u202e";
  const auto window = TextBidiWindow::resolve_display(prefix, "xy", "\u202c");
  CHECK(window);
  CHECK(!TextBidiWindow::resolve_display(prefix + 'x', "xy", "\u202c"));
  CHECK(!TextBidiWindow::resolve_display(prefix, "xyz", "\u202c"));
  CHECK(!TextBidiWindow::resolve_display(prefix, "xy", "\u202c!"));
  for (auto& ch : prefix) ch = 'a';
  CHECK(levels(window->measure()) == "11");
  const auto saved = TextBidiWindow::resolve_display(
      std::string("\u202e"), std::string(80, 'x'), std::string("\u202c"));
  CHECK(saved);
  const auto m = saved->measure();
  CHECK(m.shape_run.text == std::string(80, 'x') && levels(m) == std::string(80, '1'));
  return true;
}

bool mirrors() {
  set_default_text_shaping_backend(TextShapingBackend::native);
  const auto backend = select_text_shaping_backend().used;
  if (backend != TextShapingBackend::directwrite && backend != TextShapingBackend::harfbuzz) return true;
  const FontDescriptor font{.family = backend == TextShapingBackend::directwrite ? "Segoe UI" : "DejaVu Sans"};
  const auto left = shape_text("(", font), right = shape_text(")", font);
  CHECK(left.glyphs.size() == 1 && right.glyphs.size() == 1);
  CHECK(left.glyphs[0].glyph_id != right.glyphs[0].glyph_id);
  for (bool rtl : {true, false, true}) {
    const auto window = TextBidiWindow::resolve_display(rtl ? "א(1" : "א(a1", ")", "a");
    CHECK(window);
    const auto m = window->measure(font);
    CHECK(m.shape_run.used_backend == backend && m.shape_run.text == ")");
    CHECK(m.shape_run.glyphs.size() == 1 && m.shape_run.glyphs[0].byte_offset == 0);
    CHECK(m.shape_run.glyphs[0].glyph_id == (rtl ? left : right).glyphs[0].glyph_id);
  }
  return true;
}
} // namespace

int main() {
  set_default_text_shaping_backend(TextShapingBackend::deterministic_fallback);
  if (!examples() || !boundaries()) return 1;
  for (Text row : {"א(1)\u0483a", "א1-\u03081", "\u2068\u2067א\u2069b\u2069",
                   "\u202e(AB)\u202cX", "中𞤪\u05b0 12 א", "e\u0301א👩\u200d💻ב",
                   "א🇦🇧🇨🇩🇪", "א\r\n12", "a\r\nא(1)\u0483z", "A אב  12 ג",
                   "א\u070f\u0860\u0732.", "x\u070fAy", "x\u070f\u070f\u200dAy"}) {
    if (!partitions(row)) return 2;
  }
  return mirrors() ? 0 : 3;
}
