#include "text_syriac_controls.hpp"

namespace cgpui_test {
std::optional<std::array<SyriacControl, 2>> syriac_joiner_controls(
    const cgpui::FontDescriptor& bold, cgpui::DpiScale scale,
    const cgpui::GlyphAtlasKey& medial, const cgpui::GlyphAtlasKey& isolated) {
  using namespace cgpui;
  // Removing the leading ZWJ must produce an initial, not another
  // medial. Both letters in the unbroken pair must differ from isolated.
  const auto pair = shape_text("\u0860\u0860", bold, 32, scale);
  if (pair.used_backend != TextShapingBackend::directwrite || pair.glyph_count() != 2 ||
      !pair.missing_glyphs.empty() || pair.glyphs[0].glyph_id == medial.glyph_id) return {};
  for (const auto& glyph : text_glyph_paint_metadata(pair)) {
    if (!glyph.key.glyph_id || glyph.key.glyph_id == isolated.glyph_id ||
        glyph.key.font_face_path != medial.font_face_path ||
        glyph.key.font_face_index != medial.font_face_index) return {};
  }
  // DirectWrite can assign the leading ZWJ to its own LTR item. Keep
  // the actual offset of U+0860 and compare its face as well as its ID.
  // ZWNJ must break two real connections, not flank a lone letter.
  std::array<SyriacControl, 2> items{{
      {.text = "\u200d\u0860\u0860"}, {.text = "\u0860\u200c\u0860\u200c\u0860"}}};
  for (unsigned i = 0; i < items.size(); ++i) {
    auto& item = items[i];
    const auto shape = shape_text(item.text, bold, 32, scale);
    const unsigned center = i + 1;
    if (shape.used_backend != TextShapingBackend::directwrite || shape.glyph_count() != 2 * center + 1 ||
        shape.glyphs[center].byte_offset != 3 * center || !shape.missing_glyphs.empty()) return {};
    item.glyph = text_glyph_paint_metadata(shape)[center];
    auto expected = i ? isolated : medial;
    expected.byte_offset = 3 * center;
    expected.glyph_index = center;
    if (item.glyph.key != expected || expected.text != "\u0860") return {};
  }
  return items;
}
} // namespace cgpui_test
