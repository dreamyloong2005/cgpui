#include "cgpui/renderer/text/text_bidi_window.hpp"
#include "cgpui/renderer/text/text_visual.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>

namespace {
using namespace cgpui;
using Text = std::string_view;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

// One level per grapheme. The returned measurement, including glyph and
// byte ranges in each direction run, must be local to the requested slice.
std::string levels(const TextMeasurement& m) {
  const auto& columns = m.grapheme_columns;
  std::string result;
  for (const auto& r : m.bidi_runs) {
    if (r.column_start != result.size() || r.column_end <= r.column_start ||
        r.column_end > columns.size() || r.embedding_level > 9 ||
        (r.direction == TextShapingDirection::right_to_left) != (r.embedding_level % 2 == 1))
      return "!run";
    const auto& first = columns[r.column_start];
    const auto& last = columns[r.column_end - 1];
    if (r.byte_start != first.byte_start || r.byte_end != last.byte_end ||
        r.glyph_start != first.glyph_start || r.glyph_end != last.glyph_end ||
        r.glyph_end > m.shape_run.glyphs.size()) return "!bounds";
    result.append(r.column_end - r.column_start, static_cast<char>('0' + r.embedding_level));
  }
  return result.size() == columns.size() ? result : "!coverage";
}

struct Case { Text prefix, slice, suffix, expected; };

bool compare(Case c) {
  std::string paragraph(c.prefix);
  paragraph.append(c.slice).append(c.suffix);
  const auto begin = c.prefix.size(), end = begin + c.slice.size();
  const auto whole = measure_text(paragraph, {}, 20);
  const auto window = TextBidiWindow::resolve(paragraph, begin, end);
  CHECK(window);
  const auto m = window->measure({}, 20);
  CHECK(m.base_direction == TextShapingDirection::left_to_right);
  CHECK(m.shape_run.text == c.slice && m.shape_run.byte_length == c.slice.size());
  CHECK(levels(m) == c.expected);
  const auto count = m.grapheme_columns.size();
  std::size_t first = 0;
  while (first < whole.grapheme_columns.size() && whole.grapheme_columns[first].byte_start < begin)
    ++first;
  CHECK(first + count <= whole.grapheme_columns.size());
  const auto full_levels = levels(whole);
  CHECK(full_levels.size() == whole.grapheme_columns.size());
  CHECK(full_levels.substr(first, count) == c.expected);

  // A soft line cut out of the paragraph is a reference except where
  // it would reset whitespace at an artificial end (tested separately).
  if (c.slice.ends_with(' ')) return true;
  for (std::size_t i = 0; i <= count; ++i) {
    const auto byte = i == count ? c.slice.size() : m.grapheme_columns[i].byte_start;
    if (i < count) {
      const auto& parent = whole.grapheme_columns[first + i];
      CHECK(parent.byte_start == begin + byte);
      CHECK(parent.byte_end == begin + m.grapheme_columns[i].byte_end);
    }
    for (auto affinity : {TextCaretAffinity::upstream, TextCaretAffinity::downstream}) {
      CHECK(text_visual_caret_x(m, 0, count, byte, affinity) ==
            text_visual_caret_x(whole, first, first + count, begin + byte, affinity));
    }
  }
  return true;
}

bool context() {
  constexpr Case cases[]{
      // W1 runs on scalars before W4; the mark is not a separate caret.
      {"א", "1-\u03081", "", "212"},
      {"A اب ", "1-2", " ج", "212"}, {"A אב ", "1-2", " ג", "222"},
      {"אב ", "$12%", " ג", "2222"}, {"", "١٢", "", "22"},
      // N0: one or both brackets are outside the visible part.
      // U+0483 is NSM but occupies a separate renderer column.
      {"א(", "1)\u0483", "a", "211"}, {"א", "(1", ")a", "12"},
      {"א(", "בa", ")ג", "10"},
      // FSI needs the first strong character *after* the slice, skipping
      // a nested isolate when deciding the outer embedding.
      {"\u2068", "!?1", "א\u2069", "112"},
      {"\u2068", "\u2067א\u2069b", "\u2069", "2322"},
      {"\u202e", "ab12", "\u202c", "1111"}, {"\u202d", "ab12", "\u202c", "2222"},
      {"\u202d", "אב", "\u202c", "22"},
      // Different byte, scalar and grapheme offsets in the hidden prefix.
      {"e\u0301中𞤪", "ב\u05b0 12", " ג", "1122"},
      {"A ", "אב  ", "12 ג", "1111"},
  };
  for (const auto& c : cases) {
    if (!compare(c)) {
      std::cerr << "slice: " << c.slice << ", expected levels: " << c.expected << '\n';
      return false;
    }
  }
  const auto window = TextBidiWindow::resolve("A אב  12 ג", 2, 8);
  CHECK(window);
  const auto m = window->measure({}, 20);
  CHECK(text_visual_caret_x(m, 0, 4, 0) == 40);
  CHECK(text_visual_caret_x(m, 0, 4, 6) == 0);
  const auto spaces = text_visual_ranges(m, 0, 4, 4, 6);
  CHECK(spaces.size() == 1 && spaces[0].x == 0 && spaces[0].width == 20);
  CHECK(text_visual_caret_x(m, 0, 3, 5) == 30); // An actual soft break applies L1.
  return true;
}

bool mirrors() {
  set_default_text_shaping_backend(TextShapingBackend::native);
  const auto backend = select_text_shaping_backend().used;
  if (backend == TextShapingBackend::deterministic_fallback) return true;
  const FontDescriptor font{.family = backend == TextShapingBackend::directwrite ? "Segoe UI" :
      backend == TextShapingBackend::core_text ? "Helvetica Neue" : "DejaVu Sans"};
  const auto left = shape_text("(", font);
  const auto right = shape_text(")", font);
  CHECK(left.glyphs.size() == 1 && right.glyphs.size() == 1);
  CHECK(left.glyphs[0].glyph_id != right.glyphs[0].glyph_id);
  // Even a one-column ASCII slice needs the native direction. Neither
  // variant may poison the cache for the standalone '('.
  for (bool rtl : {true, false, true}) {
    const auto window = TextBidiWindow::resolve(rtl ? "\u202e(\u202c" : "\u202d(\u202c", 3, 4);
    CHECK(window);
    const auto m = window->measure(font);
    CHECK(m.shape_run.text == "(" && m.shape_run.used_backend == backend);
    CHECK(m.shape_run.glyphs.size() == 1);
    CHECK(m.shape_run.glyphs[0].glyph_id == (rtl ? right : left).glyphs[0].glyph_id);
    CHECK(shape_text("(", font).glyphs[0].glyph_id == left.glyphs[0].glyph_id);
  }
  // A closing bracket follows a clipped opener. Unlike a standalone
  // Arabic-number pair, the Latin strong letter makes this bracket LTR.
  const auto mixed = TextBidiWindow::resolve("א(a١)١ב", 4, 11);
  CHECK(mixed);
  const auto m = mixed->measure(font);
  CHECK(m.shape_run.used_backend == backend);
  const auto& glyphs = m.shape_run.glyphs;
  const auto close = std::ranges::find(glyphs, 2U, &TextGlyphRun::byte_offset);
  CHECK(close != glyphs.end() && close->byte_length == 1 && close->glyph_id == right.glyphs[0].glyph_id);
  if (backend != TextShapingBackend::core_text) CHECK(glyphs.size() == 4 && close == glyphs.begin() + 1);
  CHECK(levels(m) == "2021");
  return true;
}

bool bounds() {
  CHECK(!TextBidiWindow::resolve("ASCII 12", 0, 8));
  CHECK(!TextBidiWindow::resolve({}, 0, 0));
  CHECK(!TextBidiWindow::resolve("א\xff", 2, 3));
  CHECK(!TextBidiWindow::resolve("אb\xc0\x80", 2, 3)); // Malformed hidden suffix.
  constexpr Text text = "אb\u0301c";
  CHECK(!TextBidiWindow::resolve(text, 2, 2));
  CHECK(!TextBidiWindow::resolve(text, 2, 0));
  CHECK(!TextBidiWindow::resolve(text, 0, Text::npos));
  CHECK(!TextBidiWindow::resolve(text, 1, text.size())); // Inside Alef.
  CHECK(!TextBidiWindow::resolve(text, 0, 1));
  CHECK(!TextBidiWindow::resolve(text, 3, text.size())); // Between base and mark.
  CHECK(!TextBidiWindow::resolve(text, 0, 3));
  CHECK(TextBidiWindow::resolve(text, 2, 5));
  CHECK(!TextBidiWindow::resolve("א👩‍💻", 2, 6)); // Before the joiner.

  constexpr std::size_t limit = 65536;
  auto row = std::string(limit - 4, 'a') + "א12";
  CHECK(row.size() == limit);
  const auto window = TextBidiWindow::resolve(row, limit - 2, limit);
  CHECK(window);
  CHECK(!TextBidiWindow::resolve(row + 'x', limit - 2, limit));
  for (auto& ch : row) ch = 'x'; // Neither text nor levels may borrow the paragraph.
  const auto a = window->measure();
  const auto b = window->measure({.family = "Test"}, 20, {1.5F});
  CHECK(a.shape_run.text == "12" && levels(a) == "22" && a.logical_size.width == 16);
  CHECK(b.shape_run.text == "12" && levels(b) == "22" && b.shape_run.font.family == "Test");
  CHECK(b.logical_size.width == 20 && b.device_size.width == 30);
  return true;
}
} // namespace

int main() {
  cgpui::set_default_text_shaping_backend(cgpui::TextShapingBackend::deterministic_fallback);
  return context() && bounds() && mirrors() ? 0 : 1;
}
