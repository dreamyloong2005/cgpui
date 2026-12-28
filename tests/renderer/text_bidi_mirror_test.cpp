#include "cgpui/renderer/text/text_rich_text.hpp"
#include "cgpui/renderer/text/text_layout.hpp"
#include "cgpui/renderer/text/text_shape_cache.hpp"

#include <cmath>
#include <iostream>

namespace {
using namespace cgpui;

struct Case {
  std::string_view text;
  std::size_t at;
  std::string_view source, display;
};

bool compare(const Case& test, FontDescriptor font, DpiScale scale, bool bold) {
  const auto end = test.at + test.source.size();
  const RichTextRun style{test.at, end, {.font_weight = font_weight_bold}};
  const auto m = bold ? measure_rich_text(test.text, {&style, 1}, font, 24, scale)
                      : measure_text(test.text, font, 24, scale);
  const auto& shape = m.shape_run;
  if (bold) font.weight = font_weight_bold;
  const auto control = shape_text(test.display, font, 24, scale);
  if (control.glyphs.size() != 1 || !control.missing_glyphs.empty() ||
      control.used_backend != select_text_shaping_backend().used ||
      shape.used_backend != control.used_backend || shape.text != test.text ||
      test.text.substr(test.at, end - test.at) != test.source) return false;
  const auto glyphs = text_glyph_paint_metadata(shape);
  const auto reference = text_glyph_paint_metadata(control);
  for (const auto& actual : glyphs) {
    if (actual.key.byte_offset != test.at) continue;
    auto key = reference.front().key;
    key.glyph_index = actual.key.glyph_index;
    key.byte_offset = test.at;
    key.text = test.source;
    if (key != actual.key || std::abs(reference.front().advance - actual.advance) > .01F) {
      std::cerr << test.text << " byte=" << test.at << " bold=" << bold << " got="
                << actual.key.glyph_id << " expected=" << key.glyph_id << '\n';
      return false;
    }
    return true;
  }
  return false;
}

// The substring AN ')' AN needs a mirrored glyph alone, but the leading
// Latin letter inside its paired brackets makes ')' L in the paragraph.
// Font changes cannot discard that context or poison the standalone cache.
bool context(FontDescriptor font) {
  constexpr std::string_view whole = "א(a١)١", piece = "١)١";
  const auto check = [&](bool standalone) {
    auto bold = font;
    bold.weight = font_weight_bold;
    const auto control = shape_text(standalone ? "(" : ")", bold);
    const RichTextRun runs[]{{4, 9, {.font_weight = font_weight_bold}}};
    const auto run = standalone ? shape_text(piece, bold) : measure_rich_text(whole, runs, font).shape_run;
    const auto at = standalone ? 2U : 6U;
    for (const auto& g : run.glyphs) {
      if (g.byte_offset != at) continue;
      if (control.glyphs.size() == 1 && g.glyph_id == control.glyphs.front().glyph_id &&
          run.text == (standalone ? piece : whole)) return true;
      std::cerr << "lost paragraph context: standalone=" << standalone << " id=" << g.glyph_id << '\n';
    }
    return false;
  };
  for (bool first : {true, false}) {
    clear_text_shape_cache();
    if (!check(first) || !check(!first) || !check(first)) return false;
  }
  return true;
}
} // namespace

int main() {
  set_default_text_shaping_backend(TextShapingBackend::native);
  const auto backend = select_text_shaping_backend().used;
  if (backend == TextShapingBackend::deterministic_fallback) return 0;
  const FontDescriptor font{.family = backend == TextShapingBackend::directwrite ? "Segoe UI" :
      backend == TextShapingBackend::core_text ? "Helvetica Neue" : "DejaVu Sans"};
  constexpr Case tests[]{
      {"א(1)", 2, "(", ")"}, {"א(1)", 4, ")", "("},
      {"א(בa)ג", 2, "(", "("}, {"א(בa)ג", 6, ")", ")"},
      {"א([ב])", 3, "[", "]"}, {"א([ב])", 6, "]", "["},
      {"א<ב", 2, "<", ">"}, {"א<ב>", 5, ">", ">"},
      {"א«ב", 2, "«", "»"}, {"א(1)\n(1)", 6, "(", "("},
      {"א(1)\n\u2066a\u2069", 2, "(", ")"}, {"\u2066a\u2069\nא(1)", 10, "(", ")"},
      {"\u202e(AB)\u202c", 3, "(", ")"}, {"\u202e(AB)\u202c", 6, ")", "("},
      {"(\u2067א(1)\u2069)", 6, "(", ")"}, {"(\u2067א(1)\u2069)", 0, "(", "("},
  };
  bool ok = context(font);
  for (float scale : {1.F, 1.5F, 2.F}) {
    clear_text_shape_cache();
    for (bool bold : {false, true, false, true})
      for (auto test : tests) ok = compare(test, font, {scale}, bold) && ok;
  }
  return ok ? 0 : 1;
}
