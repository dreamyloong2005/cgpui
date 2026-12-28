#include "cgpui/renderer/text/text_visual.hpp"
#include "cgpui/renderer/text/text_glyph_rasterizer.hpp"
#include "text/text_measurement_internal.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using Text = std::string_view;

// ICU ubidi_setPara(base=0) fixtures, one level per grapheme, not per
// UTF-16 code unit. Arabic and Hebrew disagree about ES in "1-2".
bool levels() {
  struct Case { Text text, levels; };
  constexpr Case cases[]{
    {"A אב 12 גד X", "001112211100"}, {"A اب ١٢ ث X", "00111221100"},
    {"A بَت 12 ث X", "00111221100"}, {"A ܒܓ 12 ܡ Z", "00111221100"},
    {"A ߓߔ 12 ߕ Z", "00111221100"}, {"A ࡁࡂ 12 ࡃ Z", "00111221100"},
    {"A 𞤪𞤺 12 𞤦 Z", "00111221100"}, {"A ߓߔ ߁߂ ߕ Z", "00111111100"},
    {"A 𞤪𞤺 𞥑𞥒 𞤦 Z", "00111111100"}, {"A آب 12.34 ت X", "00111222221100"},
    {"A اب 1-2 ج Z", "001112121100"}, {"A אב 1-2 ג Z", "001112221100"},
    {"A אב   ", "0011000"}, {"אב  12  ", "11112200"},
    {"אב\r\n12", "11000"}, {"אב \tגד", "110011"}, {"אב $12% ג", "111222211"},
    {"א1-\u03081", "1212"}, {"א(1)\u0483a", "112110"},
    {"A\u2067b\u2069C", "00200"}, {"\u2068א\u2069", "010"},
    {"\u2068\u2067א\u2069b\u2069", "023220"},
  };
  for (const auto& test : cases) {
    const auto m = measure_text(test.text);
    std::string actual;
    for (const auto& r : m.bidi_runs) {
      CHECK(r.column_start == actual.size());
      CHECK((r.direction == TextShapingDirection::right_to_left) == (r.embedding_level % 2 == 1));
      actual.append(r.column_end - r.column_start, static_cast<char>('0' + r.embedding_level));
    }
    if (actual != test.levels) std::cerr << test.text << ' ' << actual << " != " << test.levels << '\n';
    CHECK(actual == test.levels);
  }
  return true;
}

bool wrapping() {
  // First line ends with a space *inside* the paragraph's RTL run.
  const auto m = measure_text("A אב 12 גד X", {}, 20);
  const auto layout = wrap_text_measurement(m, 50);
  CHECK(layout.lines.size() == 3 && layout.lines[0].column_end == 5);
  const auto& first = layout.lines[0];
  const auto rest = text_wrap_line_for_column_range(m, 5, 12, 20, 70);
  const TextWrapLine lines[]{first, rest};
  std::vector<std::size_t> order;
  const auto glyphs = text_glyph_paint_metadata(m, lines, {}, &order);
  const auto direct = text_glyph_paint_metadata(m.shape_run, lines);
  CHECK(order == std::vector<std::size_t>{0, 1, 3, 2, 4, 9, 8, 7, 5, 6, 10, 11});
  for (std::size_t i = 0; i < order.size(); ++i) {
    const auto j = order[i];
    const auto x = 10 * (i < 5 ? i : i - 5);
    CHECK(glyphs[j].origin.x == x && direct[j].origin.x == x && glyphs[j].origin.y == (i < 5 ? 0 : 20));
  }
  CHECK(text_visual_caret_x(m, 0, 5, first.byte_end) == 50);
  const Rect box{{3, 7}, {50, 80}};
  CHECK(hit_test_text_position(m, box, {5, 29}).byte_offset == m.grapheme_columns[9].byte_end);
  CHECK(hit_test_text_position(m, box, {5, 53}).byte_offset == m.grapheme_columns[10].byte_start);
  const auto hard = measure_text("אב\r\n\r\nab\nגד", {}, 20);
  const auto h = wrap_text_measurement(hard, 50);
  const auto painted = text_glyph_paint_metadata(hard, h.lines, {}, &order);
  CHECK(h.lines.size() == 4 && order == std::vector<std::size_t>{1, 0, 2, 3, 5, 4});
  CHECK(painted.size() == 6 && painted[2].key.byte_offset == 8 && painted[4].key.byte_offset == 11);
  CHECK(hit_test_text_position(hard, box, {8, 28}).byte_offset == 6);
  CHECK(hit_test_text_position(hard, box, {8, 68}).byte_offset == 15);
  return true;
}

bool control_ink() {
  for (auto text : {"\u061c", "\u200e", "\u200f", "\u202a", "\u202b", "\u202c",
                    "\u202d", "\u202e", "\u2066", "\u2067", "\u2068", "\u2069"}) {
    const auto m = measure_text(text);
    CHECK(m.shape_run.text == text && m.shape_run.total_advance == 0 && m.shape_run.missing_glyphs.empty());
    for (const auto& glyph : text_glyph_paint_metadata(m.shape_run)) {
      const auto raster = rasterize_text_glyph(glyph, glyph.key.text);
      CHECK(raster && std::ranges::all_of(raster->bitmap.alpha, [](auto a) { return a == 0; }));
    }
  }
  return true;
}

bool clusters() {
  // A synthetic two-column ligature, followed by a base + mark in one
  // column. Its ink offset must not shift the next cluster's pen.
  TextShapeRun run;
  run.text = "לאב\u05b0";
  run.byte_length = run.text.size();
  run.total_advance = 30;
  run.glyphs = {{.byte_length = 4, .advance = 20},
                {.byte_offset = 4, .byte_length = 4, .advance = 10},
                {.byte_offset = 4, .byte_length = 4, .offset = {-4, 2}}};
  const auto raw = text_glyph_paint_metadata(run);
  CHECK(raw.size() == 3 && raw[0].origin.x == 10 && raw[1].origin.x == 0 && raw[2].origin.x == 6);
  auto columns = build_text_grapheme_columns(run);
  CHECK(columns.size() == 3 && columns.back().byte_end == 8);
  const auto m = measure_shaped_text(std::move(run), std::move(columns));
  CHECK(text_visual_caret_x(m, 0, 3, 2) == 20);
  CHECK(hit_test_text_position(m, {{}, {50, 20}}, {19, 0}).byte_offset == 2);
  const auto h = wrap_text_measurement(m, 11);
  CHECK(h.lines.size() == 2 && h.lines[0].column_end == 2 && h.lines[0].size.width == 20);
  const auto wrapped = text_glyph_paint_metadata(m, h.lines, {});
  CHECK(wrapped.size() == 3 && wrapped[0].origin.x == 0 && wrapped[1].origin.x == 0 && wrapped[2].origin.x == 6);
  const auto rtl = shape_text("אבab", FontDescriptor{}, 20, {}, {.direction = TextShapingDirection::right_to_left});
  const auto reordered = text_glyph_paint_metadata(rtl);
  CHECK(reordered.size() == 4 && reordered[0].origin.x == 30 && reordered[1].origin.x == 20);
  CHECK(reordered[2].origin.x == 0 && reordered[3].origin.x == 10);
  return true;
}

bool joined_clusters() {
  // Two Syriac letters joined across a font boundary form one editable
  // column but three independent clusters. Keep the last cluster's mark.
  TextShapeRun run;
  run.text = "\u0712\u0712\u200d\u0860\u0732";
  run.byte_length = run.text.size();
  run.total_advance = 46.09375F;
  run.glyphs = {{.byte_length = 2, .advance = 12.71875F},
                {.byte_offset = 2, .byte_length = 2, .advance = 14.296875F},
                {.byte_offset = 4, .byte_length = 3, .offset = {7.96875F, 0}},
                {.byte_offset = 7, .byte_length = 5, .advance = 19.078125F},
                {.byte_offset = 7, .byte_length = 5, .offset = {-4, 2}}};
  auto cols = build_text_grapheme_columns(run);
  CHECK(cols.size() == 2 && cols[1].byte_start == 2 && cols[1].glyph_end == 5);
  const auto m = measure_shaped_text(std::move(run), std::move(cols));
  const auto lines = wrap_text_measurement(m, 60).lines;
  std::vector<std::size_t> order;
  const auto glyphs = text_glyph_paint_metadata(m, lines, {}, &order);
  const auto direct = text_glyph_paint_metadata(m.shape_run);
  CHECK(order == std::vector<std::size_t>{3, 4, 2, 1, 0});
  CHECK(glyphs.size() == 5 && direct.size() == 5 && glyphs[4].origin.y == 2);
  constexpr float x[]{33.375F, 19.078125F, 27.046875F, 0, 15.078125F};
  for (std::size_t i = 0; i < glyphs.size(); ++i) {
    CHECK(glyphs[i].key.glyph_index == i && glyphs[i].origin.x == x[i] && direct[i].origin.x == x[i]);
  }
  CHECK(text_visual_caret_x(m, 0, 2, 2) == 33.375F);
  const TextWrapLine partial[]{{.glyph_start = 2, .glyph_end = 5}};
  const auto clipped = text_glyph_paint_metadata(m, partial, {3, 0}, &order);
  CHECK(order == std::vector<std::size_t>{1, 2, 0} && clipped[0].origin.x == 30.046875F);
  // Neither an RTL prepend nor an LTR ZWJ chain in mixed text reverses.
  for (auto text : {"\u070f\u0860", "a\u200dbא"}) {
    const auto plain = measure_text(text, {}, 20);
    const auto paint = text_glyph_paint_metadata(plain.shape_run);
    CHECK(!plain.grapheme_columns.empty() && plain.grapheme_columns.front().glyph_end >= 2);
    CHECK(paint.size() >= 2);
    CHECK(paint[0].origin.x == 0 && paint[1].origin.x == 10);
  }
  return true;
}

// An RTL mark in a DirectWrite cluster has zero advance. Its actual
// outline must land on the vowel's base, not the next letter's advance.
bool hebrew_marks() {
  if (select_text_shaping_backend().used != TextShapingBackend::directwrite) return true;
  for (float dpi : {1.F, 1.5F, 2.F}) {
    const auto m = measure_text("א\u05b8ב\u05b8", {.family = "Segoe UI"}, 40, {dpi});
    CHECK(m.grapheme_columns.size() == 2 && m.shape_run.missing_glyphs.empty());
    const auto glyphs = text_glyph_paint_metadata(m.shape_run);
    for (const auto& c : m.grapheme_columns) {
      const auto x = c.column_start ? 0 : m.grapheme_columns[1].device_advance;
      bool marked = false;
      for (auto i = c.glyph_start; i < c.glyph_end; ++i) {
        const auto& g = glyphs[i];
        if (g.advance) continue;
        const auto ink = rasterize_text_glyph(g, g.key.text);
        CHECK(ink && ink->bitmap.width > 1 && ink->bitmap.height > 1);
        const auto center = g.device_origin.x + ink->left_bearing + .5F * ink->bitmap.width;
        std::cout << "qamats scale=" << dpi << " center=" << center << " base=" << x
                  << ".." << x + c.device_advance << '\n';
        CHECK(x < center && center < x + c.device_advance);
        marked = true;
      }
      CHECK(marked);
    }
  }
  return true;
}
} // namespace

int main() {
  set_default_text_shaping_backend(TextShapingBackend::deterministic_fallback);
  if (!levels() || !wrapping() || !clusters() || !joined_clusters() || !control_ink()) return 1;
  set_default_text_shaping_backend(TextShapingBackend::native);
  return levels() && hebrew_marks() && control_ink() ? 0 : 2;
}
