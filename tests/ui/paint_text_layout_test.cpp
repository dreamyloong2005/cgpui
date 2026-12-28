#include "cgpui/ui/paint.hpp"

#include <array>
#include <iostream>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  const std::string source = "Sea 海 and e\u0301\r\nSecond line\nThird";
  const Rect bounds{{5, 8}, {52, 1}};
  const DpiScale scale{1.5F};
  const Color ink{0.25F, 0, 0.75F, 1};
  const FontDescriptor font{.family = "sans-serif"};
  for (const auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    const auto reference = measure_text(source, font, 14, scale);
    const auto lines = wrap_text_measurement(reference, bounds.size.width);
    const auto glyphs = text_glyph_paint_metadata(reference.shape_run, lines.lines, bounds.origin);
    CHECK(lines.lines.size() >= 3 && !glyphs.empty());
    PaintList list;
    list.set_scale(scale);
    list.push_clip({{0, 0}, {100, 150}});
    list.push_metadata({.opacity = 0.5F});
    TextMeasurementCache cache;
    for (bool cached : {false, true}) {
      list.set_text_measurement_cache(cached ? &cache : nullptr);
      std::string text = source;
      std::array runs{RichTextRun{.byte_end = 3, .attributes = {.link_id = RichTextLinkId{55}}}};
      std::array images{RichTextInlineImageRun{.image_id = {19}, .byte_start = 4, .byte_end = 7}};
      list.fill_text(bounds, ink, text, font, 14);
      list.fill_rich_text(bounds, ink, text, runs, images, font, 14);
      text.clear();
      runs[0] = {};
      images[0] = {};
    }
    CHECK(cache.lookup_count() == 2 && cache.hit_count() == 1 && cache.entry_count() == 1);
    cache.clear();
    CHECK(list.commands().size() == 4);
    std::size_t index = 0;
    for (const auto& cmd : list.commands()) {
      const auto& p = cmd.text;
      CHECK(cmd.kind == PaintCommandKind::text && cmd.clip_rect && cmd.metadata.opacity == 0.5F);
      CHECK(p.content == source && p.byte_length == source.size() && p.font == reference.shape_run.font);
      CHECK(p.font_size == 14 && p.device_font_size == 21 && p.scale.value == scale.value && p.color.r == ink.r);
      CHECK(p.bounds.size.height == lines.logical_size.height && p.lines.size() == lines.lines.size());
      for (std::size_t i = 0; i < p.lines.size(); ++i) {
        CHECK(p.lines[i].byte_start == lines.lines[i].byte_start && p.lines[i].byte_end == lines.lines[i].byte_end);
        CHECK(p.lines[i].origin.y == lines.lines[i].origin.y && p.lines[i].break_kind == lines.lines[i].break_kind);
      }
      CHECK(p.glyphs.size() == glyphs.size());
      for (std::size_t i = 0; i < glyphs.size(); ++i) {
        CHECK(p.glyphs[i].key == glyphs[i].key && p.glyphs[i].origin.x == glyphs[i].origin.x);
        CHECK(p.glyphs[i].origin.y == glyphs[i].origin.y && p.glyphs[i].device_baseline == glyphs[i].device_baseline);
      }
      if (index++ % 2) {
        CHECK(p.rich_text_runs.size() == 1 && p.rich_text_runs[0].attributes.link_id == RichTextLinkId{55});
        CHECK(p.rich_text_inline_images.size() == 1 && p.rich_text_inline_images[0].image_id == ImageAssetId{19});
      } else CHECK(p.rich_text_runs.empty() && p.rich_text_inline_images.empty());
    }
  }
  return 0;
}
