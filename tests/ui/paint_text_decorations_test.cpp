#include "cgpui/ui/paint.hpp"

#include <array>
#include <cmath>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using enum RichTextDecoration;
constexpr Color base{.2F, .3F, .4F, .8F}, ink{1, .5F, 0, .6F};
constexpr Rect bounds{{11, 13}, {350, 1}};
constexpr auto both = underline | strikethrough;

bool near(float a, float b) { return std::abs(a - b) < .01F; }
bool same(Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }
} // namespace

int main() {
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (const float dpi : {1.F, 1.5F, 2.F}) {
      PaintList list;
      list.set_scale({dpi});
      list.push_clip({{3, 4}, {550, 220}});
      list.push_metadata({.opacity = .75F});
      TextMeasurementCache cache;
      list.set_text_measurement_cache(&cache);
      const std::array styles{
          RichTextRun{1, 5, {.foreground = ink, .decorations = both}},
          RichTextRun{6, 8, {.decorations = strikethrough}}};
      list.fill_rich_text(bounds, base, "A海X YZ", styles);
      const auto& cmds = list.commands();
      CHECK(cache.lookup_count() == 1 && cmds.size() == 4);
      CHECK(cmds.back().kind == PaintCommandKind::text);
      const auto& text = cmds.back().text;
      CHECK(text.rich_text_runs.size() == 2 && text.lines.size() == 1);
      float left = bounds.origin.x, right = left, last = left, end = left;
      for (const auto& glyph : text.glyphs) {
        if (glyph.key.byte_offset < 1) left += glyph.advance;
        if (glyph.key.byte_offset < 5) right += glyph.advance;
        if (glyph.key.byte_offset < 6) last += glyph.advance;
        end += glyph.advance;
      }
      const float baseline = bounds.origin.y + text.lines.front().metrics.baseline;
      for (int i = 0; i != 3; ++i) {
        const auto& cmd = cmds[i];
        CHECK(cmd.kind == PaintCommandKind::solid_rect && cmd.clip_rect && cmd.clip_rect->origin.x == 3);
        CHECK(cmd.metadata.opacity == .75F && same(cmd.solid_rect.color, i < 2 ? ink : base));
        const auto [origin, size] = cmd.solid_rect.rect;
        CHECK(near(origin.x, i < 2 ? left : last) && near(size.width, i < 2 ? right - left : end - last));
        CHECK(size.height * dpi >= .99F && near(size.height * dpi, std::round(size.height * dpi)));
        CHECK(i == 0 ? origin.y >= baseline : origin.y > bounds.origin.y && origin.y < baseline);
      }

      // Hard breaks skip glyphs. Neither the gap nor a soft wrap may join
      // two lines, and the next line must still start at the original x.
      list.clear();
      list.set_scale({dpi});
      constexpr std::string_view block = "abcdef\r\n\n中文abc";
      const std::array whole{RichTextRun{0, block.size(), {.decorations = underline}}};
      list.fill_rich_text({bounds.origin, {33, 1}}, base, block, whole);
      const auto& wrapped = list.commands().back().text;
      CHECK(wrapped.lines.size() >= 4);
      std::size_t index = 0;
      for (const auto& line : wrapped.lines) {
        if (!line.size.width) continue;
        CHECK(index + 1 < list.commands().size());
        const auto rect = list.commands()[index++].solid_rect.rect;
        CHECK(near(rect.origin.x, bounds.origin.x) && near(rect.size.width, line.size.width));
        CHECK(rect.origin.y >= bounds.origin.y + line.origin.y + line.metrics.baseline);
      }
      CHECK(index + 1 == list.commands().size());
    }
  }
  // An invalid run list must fail closed as a whole, just like glyph color.
  const RichTextRun first{0, 1, {.decorations = both}};
  for (auto bad : {RichTextRun{0, 4}, RichTextRun{1, 1}, RichTextRun{1, 2},
                   RichTextRun{2, 4}, RichTextRun{4, 6}}) {
    PaintList list;
    list.fill_rich_text(bounds, base, "a海b", std::array{first, bad});
    CHECK(list.commands().size() == 1 && list.commands().front().kind == PaintCommandKind::text);
  }
  return 0;
}
