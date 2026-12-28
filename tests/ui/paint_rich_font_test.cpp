#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/text_rich_text_activation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  constexpr std::string_view text = "Spring tide\r\nwind 🌊";
  constexpr Rect rect{{4, 7}, {67, 10}};
  constexpr DpiScale scale{1.5F};
  const FontDescriptor font{.family = "sans-serif"};
  for (const auto backend : {TextShapingBackend::native, TextShapingBackend::deterministic_fallback}) {
    set_default_text_shaping_backend(backend);
    PaintList list;
    TextMeasurementCache cache;
    list.set_scale(scale);
    list.set_text_measurement_cache(&cache);
    list.fill_text(rect, {}, text, font, 17);
    for (bool italic : {false, true, false}) {
      std::array runs{RichTextRun{0, 6, {.font_weight = font_weight_bold}},
                      RichTextRun{7, 11, {.decorations = RichTextDecoration::strikethrough,
                                           .font_style = italic ? FontStyle::italic : FontStyle::normal}}};
      const auto m = measure_rich_text(text, runs, font, 17, scale);
      const auto layout = wrap_text_measurement(m, rect.size.width);
      const auto expected = text_glyph_paint_metadata(m.shape_run, layout.lines, rect.origin);
      list.fill_rich_text(rect, {}, text, runs, {}, font, 17);
      CHECK(list.commands().back().kind == PaintCommandKind::text);
      const auto& paint = list.commands().back().text;
      CHECK(paint.font == font && paint.lines.size() == layout.lines.size() && paint.lines.size() > 2);
      CHECK(paint.glyphs.size() == expected.size() && paint.rich_text_runs.size() == 2);
      CHECK(paint.rich_text_runs[1].attributes == runs[1].attributes && paint.content == text);
      for (std::size_t i = 0; i < expected.size(); ++i) {
        const auto& g = paint.glyphs[i];
        CHECK(g.key == expected[i].key && g.origin.x == expected[i].origin.x &&
              g.origin.y == expected[i].origin.y && g.device_baseline == expected[i].device_baseline);
      }
    }
    CHECK(cache.entry_count() == 1 && cache.hit_count() == 0 && cache.lookup_count() == 1);
    constexpr RichTextRun color[]{ {0, 2, {.foreground = Color{1, 0, 0, 1}}} };
    list.fill_rich_text(rect, {}, text, color, {}, font, 17);
    CHECK(cache.entry_count() == 1 && cache.hit_count() == 1);
    const auto& plain = list.commands().front().text;
    const auto& restored = list.commands().back().text;
    CHECK(std::ranges::equal(plain.glyphs, restored.glyphs, {}, &TextGlyphPaint::key, &TextGlyphPaint::key));

    // The link and its underline must follow a style-dependent prefix.
    constexpr std::string_view phrase = "MMMMMMMM link";
    constexpr RichTextRun link[]{
        {0, 8, {.font_weight = font_weight_bold}},
        {9, 13, {.decorations = RichTextDecoration::underline, .link_id = RichTextLinkId{42},
                 .font_style = FontStyle::italic}}};
    constexpr Rect bounds{{8, 3}, {500, 30}};
    const auto measured = measure_rich_text(phrase, link, font, 17, scale);
    PaintList linked;
    linked.set_scale(scale);
    linked.fill_rich_text(bounds, {}, phrase, link, {}, font, 17);
    CHECK(linked.commands().size() == 2 && linked.commands()[0].kind == PaintCommandKind::solid_rect);
    const auto& line = linked.commands()[0].solid_rect.rect;
    float x = bounds.origin.x;
    for (const auto& glyph : linked.commands()[1].text.glyphs)
      if (glyph.key.byte_offset < 9) x += glyph.advance;
    CHECK(std::abs(x - line.origin.x) < .01F);
    CHECK(std::abs(x + line.size.width - bounds.origin.x - measured.logical_size.width) < .01F);
    const auto hit = rich_text_link_activation_at_point(link, measured, bounds,
        {.button = MouseButton::left, .pressed = false, .click_count = 1, .position = {x + .25F, 12}});
    CHECK(hit && hit->link_id.value == 42 && hit->text_hit.byte_offset == 9);
  }
  return 0;
}
