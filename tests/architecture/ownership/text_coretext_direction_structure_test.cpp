#include "scene_structure.hpp"

int main() try {
  using scene_guard::check;
  const std::string text = "src/renderer/text/";
  check(text + "text_coretext_items_internal.hpp", {"classCoreTextItems", "structCoreTextItem"},
        {"<CoreText/", "\"CoreText/", "CTLineRef", "cgpui/ui/"}, 50);
  check(text + "text_coretext_items.cpp", {"request.fixed_direction", "bidi_shape_spans(",
        "native_text_control(", "text_shaping_decode_utf8(", "append_core_text_clusters(",
        "builder.add_glyph("}, {"<CoreText/", "\"CoreText/", "CTLineRef", "bidi_levels(", "shape_text("}, 90);
  check(text + "text_shaping_coretext_macos.cpp", {"CoreTextItems", "CTLineCreateWithAttributedString(",
        "kCTTypesetterOptionForcedEmbeddingLevel", "CTTypesetterCreateWithAttributedStringAndOptions(",
        "CTTypesetterCreateLine(", "CTRunGetStringIndices(", "item.offsets[unit]",
        "append_core_text_clusters(", "builder.finish("},
        {"bidi_levels(", "text_bracket_data", "CTFontDrawGlyphs", "cgpui/ui/"}, 200);
  check(text + "text_shaping_native.cpp", {"native_text_control("}, {"<CoreText/", "\"CoreText/"});
  check("packages/renderer/mcpp.toml", {"text_coretext_items.cpp", "text_shaping_coretext_macos.cpp"});
  check("tests/renderer/mcpp.toml", {"text_coretext_direction_test.cpp", "text_coretext_items_test.cpp"});
  check("tests/renderer/text_coretext_items_test.cpp", {"CoreTextItems", "append_core_text_clusters("},
        {"<CoreText/", "\"CoreText/", "TextShapingBackend::core_text"}, 125);
  check("tests/renderer/text_coretext_direction_test.cpp", {"TextShapingBackend::core_text",
        "TextBidiWindow::resolve(", "TextBidiWindow::resolve_display(", "measure_rich_text(",
        "text_shape_cache_statistics("}, {"_internal.hpp", "<CoreText/", "\"CoreText/", "deterministic_fallback"}, 155);
  for (const auto* file : {"window", "mirror"})
    check(std::string("tests/renderer/text_bidi_") + file + "_test.cpp", {"TextShapingBackend::core_text"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
