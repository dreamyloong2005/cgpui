#include "text_syriac_words.hpp"

#include "cgpui/renderer/text/text_glyphs.hpp"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <set>

namespace cgpui_test {
namespace {
using namespace cgpui;

// Control words use only ordinary letters for which DirectWrite selects
// each form natively. Compare the actual face, not hard-coded glyph IDs.
enum Form { isolated, final_form, med2, fin2, fin3 };
constexpr std::string_view references[]{
    "\u0710", "\u0712\u0710", "\u0712\u0710\u0712", "\u0717\u0710", "\u0715\u0710"};
struct Case {
  std::string_view word;
  std::size_t index;
  Form form;
};
constexpr Case cases[]{
    {"\u0712\u0710\u0860", 1, med2}, {"\u0712\u0710\u0867", 1, med2},
    {"\u0715\u0710\u0860", 1, isolated}, {"\u0717\u0710\u0860", 1, isolated},
    {"\u0710\u0710", 1, fin2}, {"\u0710\u0710\u0710", 1, isolated},
    {"\u0710\u0710\u0710", 2, fin2}, {"\u0860\u0710\u0710", 1, med2},
    {"\u0860\u0710\u0710", 2, fin2}, {"\u0867\u0710", 1, fin2},
    {"\u0860\u0710", 1, final_form}, {"\u0860\u0715\u0710", 2, fin3},
    {"\u200d\u0710", 1, final_form}, {"\u200c\u0710", 1, isolated},
    {"\u0712\u0710\u200c\u0860", 1, final_form},
};

bool check(const FontDescriptor& font, DpiScale scale, std::string_view path) {
  const auto shape = [&](std::string_view word) {
    const auto run = shape_text(word, font, 32, scale);
    auto paint = text_glyph_paint_metadata(run);
    if (run.used_backend != TextShapingBackend::directwrite || !run.missing_glyphs.empty() ||
        run.text != word || paint.size() != run.glyph_count()) paint.clear();
    std::size_t byte = 0;
    for (const auto& glyph : paint) {
      const auto& key = glyph.key;
      if (!key.glyph_id || key.font_face_path != path || key.font_face_index || key.synthetic_oblique ||
          key.synthetic_bold != (font.weight == 700) || key.byte_offset != byte || !key.byte_length ||
          key.text != word.substr(byte, key.byte_length)) return decltype(paint){};
      byte += key.byte_length;
    }
    if (byte != word.size()) paint.clear();
    return paint;
  };
  TextGlyphPaint forms[std::size(references)];
  std::set<std::uint32_t> distinct;
  for (std::size_t i = 0; i < std::size(references); ++i) {
    const auto paint = shape(references[i]);
    if (paint.size() != references[i].size() / 2) return false;
    forms[i] = paint[i == isolated ? 0 : 1];
    if (!distinct.insert(forms[i].key.glyph_id).second) return false;
  }
  const auto single = shape("\u0860");
  if (single.size() != 1) return false;
  for (const auto& item : cases) {
    const auto paint = shape(item.word);
    if (paint.size() <= item.index) return false;
    const auto& actual = paint[item.index];
    const auto& expected = forms[item.form];
    if (actual.key.text != "\u0710" || actual.key.glyph_id != expected.key.glyph_id ||
        std::abs(actual.advance - expected.advance) > 0.0001F) return false;
    // Alaph never joins its successor, even when taking its med2 form.
    if (item.word.ends_with("\u0860") && paint.back().key.glyph_id != single.front().key.glyph_id)
      return false;
  }
  return true;
}
} // namespace

bool syriac_alaph(CursiveSample sample, DpiScale scale, std::string_view path) {
  for (int weight : {400, 700}) {
    const FontDescriptor font{.family = sample.family, .weight = static_cast<std::uint16_t>(weight)};
    if (!check(font, scale, path)) {
      std::cerr << "Alaph forms failed: weight=" << weight << " scale=" << scale.value << '\n';
      return false;
    }
    std::cout << "Alaph forms=" << std::size(cases) << " weight=" << weight << " scale=" << scale.value << '\n';
  }
  return true;
}
} // namespace cgpui_test
