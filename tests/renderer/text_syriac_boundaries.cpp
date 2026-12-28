#include "text_syriac_words.hpp"

#include "cgpui/renderer/text/text_glyphs.hpp"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

namespace cgpui_test {
namespace {
using namespace cgpui;
using Direction = TextShapingDirection;

bool near_value(float a, float b) {
  return std::abs(a - b) <= 0.0001F;
}

bool check(const FontDescriptor& font, DpiScale scale, std::string_view path, Direction direction) {
  const bool rtl = direction == Direction::right_to_left;
  const auto shape = [&](std::string_view text) -> std::vector<TextGlyphPaint> {
    const auto run = direction == Direction::auto_direction ? shape_text(text, font, 32, scale)
        : shape_text(text, font, 32, scale, {.direction = direction});
    auto paint = text_glyph_paint_metadata(run);
    if (run.used_backend != TextShapingBackend::directwrite || !run.missing_glyphs.empty() ||
        run.direction != (rtl ? Direction::right_to_left : Direction::left_to_right) ||
        run.text != text || run.byte_length != text.size() || paint.size() != run.glyph_count()) return {};
    std::size_t byte = 0;
    float width = 0;
    for (std::size_t i = 0; i < paint.size(); ++i) {
      const auto& g = run.glyphs[i];
      const auto& p = paint[i];
      const auto& k = p.key;
      if (k.font_face_path != path || k.font_face_index || k.synthetic_oblique ||
          k.synthetic_bold != (font.weight == 700) || k.glyph_index != i || !g.glyph_id ||
          k.glyph_id != g.glyph_id || k.byte_offset != byte || g.byte_offset != byte ||
          byte >= text.size() || g.byte_length != (text == " " ? 1U : 3U) || k.byte_length != g.byte_length ||
          k.text != text.substr(byte, g.byte_length) || !near_value(p.advance, g.advance) ||
          !near_value(p.origin.y, g.offset.y) || !near_value(g.offset.x, 0)) return {};
      width += g.advance;
      byte += g.byte_length;
    }
    if (byte != text.size() || !near_value(width, run.total_advance)) return {};
    return paint;
  };
  const auto letter = shape("\u0860");
  const auto space = shape(" ");
  if (letter.size() != 1 || space.size() != 1 || !(letter[0].advance > 0) ||
      !(space[0].advance > 0) || letter[0].key.glyph_id == space[0].key.glyph_id) return false;
  for (std::string_view text : {"\u0860\u200c", "\u200c\u0860", "\u200c\u0860\u200c"}) {
    const auto row = shape(text);
    if (row.size() != text.size() / 3) return false;
    const auto anchor = text.find("\u0860");
    for (const auto& p : row) {
      const bool control = p.key.byte_offset != anchor;
      const bool after = rtl ? p.key.byte_offset < anchor : p.key.byte_offset > anchor;
      // Compare with the isolated letter, never with the control's own offset.
      if (p.key.glyph_id != (control ? space[0].key.glyph_id : letter[0].key.glyph_id) ||
          !near_value(p.advance, control ? 0 : letter[0].advance) ||
          !near_value(p.origin.x, after ? letter[0].advance : 0)) return false;
    }
  }
  return true;
}
} // namespace

bool syriac_boundaries(CursiveSample sample, cgpui::DpiScale scale, std::string_view required_path) {
  for (int weight : {400, 700}) {
    const cgpui::FontDescriptor font{.family = sample.family, .weight = static_cast<std::uint16_t>(weight)};
    for (auto direction : {Direction::auto_direction, Direction::left_to_right, Direction::right_to_left}) {
      if (!check(font, scale, required_path, direction)) {
        std::cerr << "Syriac boundary failed: direction=" << static_cast<int>(direction)
                  << " weight=" << weight << " scale=" << scale.value << '\n';
        return false;
      }
    }
  }
  return true;
}
} // namespace cgpui_test
